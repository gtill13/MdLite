#include "MarkdownRenderer.h"

#include <QRegularExpression>
#include <QStringList>

#ifdef MDLITE_HAVE_CMARK_GFM
#include <cmark-gfm.h>

#include <cstdlib>
#include <mutex>

// Os headers das extensões variam por distribuição: o upstream/Arch os
// instala junto ao cmark-gfm.h, enquanto o pacote do Debian/Ubuntu
// (libcmark-gfm-dev) os omite ou move para o subdiretório cmark-gfm/.
// Nesses casos declaramos as três funções usadas (ABI pública e estável).
#if __has_include(<cmark-gfm-core-extensions.h>)
#include <cmark-gfm-core-extensions.h>
#else
extern "C" void cmark_gfm_core_extensions_ensure_registered(void);
#endif

#if __has_include(<cmark-gfm-extension_api.h>)
#include <cmark-gfm-extension_api.h>
#elif __has_include(<cmark-gfm/cmark-gfm-extension_api.h>)
#include <cmark-gfm/cmark-gfm-extension_api.h>
#else
extern "C" {
cmark_syntax_extension *cmark_find_syntax_extension(const char *name);
int cmark_parser_attach_syntax_extension(cmark_parser *parser,
                                         cmark_syntax_extension *extension);
}
#endif
#endif

namespace {

// QString::startsWith(a partir de uma posição) não existe no Qt 6.
bool startsWithAt(const QString &text, const QString &prefix, int pos)
{
    return pos >= 0 && pos + prefix.size() <= text.size()
           && text.mid(pos, prefix.size()) == prefix;
}

QString escapeHtml(const QString &text)
{
    QString out = text;
    out.replace(QLatin1Char('&'), QStringLiteral("&amp;"));
    out.replace(QLatin1Char('<'), QStringLiteral("&lt;"));
    out.replace(QLatin1Char('>'), QStringLiteral("&gt;"));
    out.replace(QLatin1Char('"'), QStringLiteral("&quot;"));
    return out;
}

// ---------------------------------------------------------------------------
// Renderer embutido (fallback sem cmark-gfm)
// Subconjunto CommonMark/GFM suficiente para edição: títulos, parágrafos,
// listas (incl. tarefas), citações, código, links/imagens, tabelas, negrito,
// itálico e tachado. A interface é a mesma usada com o cmark-gfm.
// ---------------------------------------------------------------------------

QString renderInline(const QString &text)
{
    QString out;
    QString plain;
    const int n = text.size();

    auto flushPlain = [&out, &plain]() {
        out += escapeHtml(plain);
        plain.clear();
    };

    int i = 0;
    while (i < n) {
        const QChar c = text.at(i);

        // Código inline: `codigo`
        if (c == QLatin1Char('`')) {
            const int end = text.indexOf(QLatin1Char('`'), i + 1);
            if (end > i + 1) {
                flushPlain();
                out += QStringLiteral("<code>") + escapeHtml(text.mid(i + 1, end - i - 1))
                       + QStringLiteral("</code>");
                i = end + 1;
                continue;
            }
        }

        // Link [texto](url) e imagem ![alt](src)
        const bool isImage = c == QLatin1Char('!') && i + 1 < n && text.at(i + 1) == QLatin1Char('[');
        if (isImage || c == QLatin1Char('[')) {
            const int bracket = isImage ? i + 1 : i;
            const int closeBracket = text.indexOf(QLatin1Char(']'), bracket + 1);
            if (closeBracket > bracket && closeBracket + 1 < n
                && text.at(closeBracket + 1) == QLatin1Char('(')) {
                const int closeParen = text.indexOf(QLatin1Char(')'), closeBracket + 2);
                if (closeParen > closeBracket + 2) {
                    flushPlain();
                    const QString inner = text.mid(bracket + 1, closeBracket - bracket - 1);
                    const QString url = text.mid(closeBracket + 2, closeParen - closeBracket - 2).trimmed();
                    if (isImage) {
                        out += QStringLiteral("<img src=\"") + escapeHtml(url)
                               + QStringLiteral("\" alt=\"") + escapeHtml(inner)
                               + QStringLiteral("\" />");
                    } else {
                        out += QStringLiteral("<a href=\"") + escapeHtml(url)
                               + QStringLiteral("\">") + renderInline(inner)
                               + QStringLiteral("</a>");
                    }
                    i = closeParen + 1;
                    continue;
                }
            }
        }

        // Negrito **texto** / __texto__
        if (startsWithAt(text, QStringLiteral("**"), i) || startsWithAt(text, QStringLiteral("__"), i)) {
            const QString delim = text.mid(i, 2);
            const int end = text.indexOf(delim, i + 2);
            if (end > i + 2) {
                flushPlain();
                out += QStringLiteral("<strong>") + renderInline(text.mid(i + 2, end - i - 2))
                       + QStringLiteral("</strong>");
                i = end + 2;
                continue;
            }
        }

        // Tachado ~~texto~~
        if (startsWithAt(text, QStringLiteral("~~"), i)) {
            const int end = text.indexOf(QStringLiteral("~~"), i + 2);
            if (end > i + 2) {
                flushPlain();
                out += QStringLiteral("<del>") + renderInline(text.mid(i + 2, end - i - 2))
                       + QStringLiteral("</del>");
                i = end + 2;
                continue;
            }
        }

        // Itálico *texto* / _texto_ (o "_" não abre no meio de palavras,
        // para não quebrar snake_case).
        if (c == QLatin1Char('*') || c == QLatin1Char('_')) {
            bool allowed = true;
            if (c == QLatin1Char('_') && i > 0 && text.at(i - 1).isLetterOrNumber())
                allowed = false;
            if (allowed) {
                const int end = text.indexOf(c, i + 1);
                if (end > i + 1) {
                    flushPlain();
                    out += QStringLiteral("<em>") + renderInline(text.mid(i + 1, end - i - 1))
                           + QStringLiteral("</em>");
                    i = end + 1;
                    continue;
                }
            }
        }

        plain += c;
        ++i;
    }

    flushPlain();
    return out;
}

QStringList splitTableRow(const QString &line)
{
    QString trimmed = line.trimmed();
    if (trimmed.startsWith(QLatin1Char('|')))
        trimmed.remove(0, 1);
    if (trimmed.endsWith(QLatin1Char('|')) && !trimmed.isEmpty())
        trimmed.chop(1);

    QStringList cells = trimmed.split(QLatin1Char('|'), Qt::KeepEmptyParts);
    for (QString &cell : cells)
        cell = cell.trimmed();
    return cells;
}

// Se `line` for a linha de separação de uma tabela GFM, preenche `aligns`
// ("left"/"center"/"right"/"") no número de colunas e retorna true.
bool parseTableSeparator(const QString &line, QStringList &aligns)
{
    static const QRegularExpression sepRe(QStringLiteral(R"(^:?-+:?$)")
    );
    aligns.clear();
    const QStringList cells = splitTableRow(line);
    if (cells.isEmpty())
        return false;
    for (const QString &cell : cells) {
        if (!sepRe.match(cell).hasMatch())
            return false;
        const bool leftColon = cell.startsWith(QLatin1Char(':'));
        const bool rightColon = cell.endsWith(QLatin1Char(':'));
        aligns.append(leftColon && rightColon ? QStringLiteral("center")
                        : rightColon             ? QStringLiteral("right")
                        : leftColon              ? QStringLiteral("left")
                                                 : QString());
    }
    return true;
}

bool isTableStart(const QStringList &lines, int idx)
{
    if (idx + 1 >= lines.size() || !lines.at(idx).contains(QLatin1Char('|')))
        return false;
    QStringList aligns;
    return parseTableSeparator(lines.at(idx + 1), aligns)
           && aligns.size() == splitTableRow(lines.at(idx)).size();
}

bool startsBlock(const QStringList &lines, int idx)
{
    static const QRegularExpression headingRe(QStringLiteral(R"(^#{1,6}\s+)"));
    static const QRegularExpression hrRe(QStringLiteral(R"(^\s*([-*_])(\s*\1){2,}\s*$)"));
    static const QRegularExpression listRe(QStringLiteral(R"(^\s*(?:[-*+]|\d+[.)])\s+)"));

    const QString &line = lines.at(idx);
    const QString trimmed = line.trimmed();
    return headingRe.match(line).hasMatch()
           || trimmed.startsWith(QStringLiteral("```"))
           || trimmed.startsWith(QLatin1Char('>'))
           || hrRe.match(line).hasMatch()
           || listRe.match(line).hasMatch()
           || isTableStart(lines, idx);
}

QString renderBundled(const QString &markdown)
{
    QString normalized = markdown;
    normalized.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    normalized.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    const QStringList lines = normalized.split(QLatin1Char('\n'));
    const int n = lines.size();

    static const QRegularExpression headingRe(QStringLiteral(R"(^(#{1,6})\s+(.+?)\s*#*\s*$)"));
    static const QRegularExpression hrRe(QStringLiteral(R"(^\s*([-*_])(\s*\1){2,}\s*$)"));
    static const QRegularExpression listRe(QStringLiteral(R"(^\s*(?:([-*+])|(\d+)[.)])\s+(.*)$)"));

    QString out;
    int i = 0;
    while (i < n) {
        const QString &line = lines.at(i);
        const QString trimmed = line.trimmed();

        if (trimmed.isEmpty()) {
            ++i;
            continue;
        }

        // Bloco de código cercado (```)
        if (trimmed.startsWith(QStringLiteral("```"))) {
            const QString lang = trimmed.mid(3).trimmed().split(QChar(' ')).first();
            QStringList code;
            ++i;
            while (i < n && !lines.at(i).trimmed().startsWith(QStringLiteral("```"))) {
                code.append(lines.at(i));
                ++i;
            }
            if (i < n)
                ++i; // fecha a cerca
            out += QStringLiteral("<pre>");
            if (!lang.isEmpty())
                out += QStringLiteral("<code class=\"language-") + escapeHtml(lang)
                       + QStringLiteral("\">");
            else
                out += QStringLiteral("<code>");
            out += escapeHtml(code.join(QStringLiteral("\n")));
            out += QStringLiteral("</code></pre>\n");
            continue;
        }

        // Título ATX
        const QRegularExpressionMatch heading = headingRe.match(line);
        if (heading.hasMatch()) {
            const int level = heading.captured(1).size();
            out += QStringLiteral("<h%1>%2</h1>\n")
                       .arg(level)
                       .arg(renderInline(heading.captured(2)));
            ++i;
            continue;
        }

        // Linha horizontal
        if (hrRe.match(line).hasMatch()) {
            out += QStringLiteral("<hr />\n");
            ++i;
            continue;
        }

        // Tabela GFM
        if (isTableStart(lines, i)) {
            QStringList aligns;
            parseTableSeparator(lines.at(i + 1), aligns);
            const QStringList header = splitTableRow(line);
            out += QStringLiteral("<table>\n<thead><tr>");
            for (int col = 0; col < header.size(); ++col) {
                out += QStringLiteral("<th");
                if (!aligns.at(col).isEmpty())
                    out += QStringLiteral(" align=\"") + aligns.at(col) + QLatin1Char('"');
                out += QLatin1Char('>') + renderInline(header.at(col)) + QStringLiteral("</th>");
            }
            out += QStringLiteral("</tr></thead>\n<tbody>\n");
            i += 2;
            while (i < n && !lines.at(i).trimmed().isEmpty()
                   && lines.at(i).contains(QLatin1Char('|'))) {
                const QStringList cells = splitTableRow(lines.at(i));
                out += QStringLiteral("<tr>");
                for (int col = 0; col < header.size(); ++col) {
                    out += QStringLiteral("<td");
                    if (!aligns.at(col).isEmpty())
                        out += QStringLiteral(" align=\"") + aligns.at(col) + QLatin1Char('"');
                    out += QLatin1Char('>')
                           + renderInline(col < cells.size() ? cells.at(col) : QString())
                           + QStringLiteral("</td>");
                }
                out += QStringLiteral("</tr>\n");
                ++i;
            }
            out += QStringLiteral("</tbody></table>\n");
            continue;
        }

        // Citação: linhas consecutivas começando com '>'
        if (trimmed.startsWith(QLatin1Char('>'))) {
            QStringList inner;
            while (i < n && lines.at(i).trimmed().startsWith(QLatin1Char('>'))) {
                QString stripped = lines.at(i).trimmed().mid(1);
                if (stripped.startsWith(QChar(' ')))
                    stripped.remove(0, 1);
                inner.append(renderInline(stripped));
                ++i;
            }
            out += QStringLiteral("<blockquote><p>") + inner.join(QStringLiteral("<br />"))
                   + QStringLiteral("</p></blockquote>\n");
            continue;
        }

        // Lista (simples, sem aninhamento)
        const QRegularExpressionMatch listMatch = listRe.match(line);
        if (listMatch.hasMatch()) {
            const bool ordered = !listMatch.captured(2).isEmpty();
            out += ordered ? QStringLiteral("<ol>\n") : QStringLiteral("<ul>\n");
            while (i < n) {
                const QRegularExpressionMatch m = listRe.match(lines.at(i));
                if (!m.hasMatch() || (m.captured(2).isEmpty() == ordered))
                    break;
                QString item = m.captured(3);
                QString prefix;
                if (item.startsWith(QStringLiteral("[ ] "))) {
                    prefix = QStringLiteral("☐ ");
                    item = item.mid(4);
                } else if (item.startsWith(QStringLiteral("[x] "))
                           || item.startsWith(QStringLiteral("[X] "))) {
                    prefix = QStringLiteral("☑ ");
                    item = item.mid(4);
                }
                out += QStringLiteral("<li>") + prefix + renderInline(item)
                       + QStringLiteral("</li>\n");
                ++i;
            }
            out += ordered ? QStringLiteral("</ol>\n") : QStringLiteral("</ul>\n");
            continue;
        }

        // Parágrafo: acumula até linha em branco ou início de outro bloco.
        QStringList parts;
        while (i < n && !lines.at(i).trimmed().isEmpty()
               && (parts.isEmpty() || !startsBlock(lines, i))) {
            parts.append(renderInline(lines.at(i).trimmed()));
            ++i;
        }
        out += QStringLiteral("<p>") + parts.join(QStringLiteral("<br />"))
               + QStringLiteral("</p>\n");
    }
    return out;
}

#ifdef MDLITE_HAVE_CMARK_GFM
QString renderWithCMarkGfm(const QString &markdown)
{
    // CMARK_OPT_DEFAULT == modo "safe": HTML puro é escapado e URLs
    // javascript: são filtradas -- o preview nunca executa markup do arquivo.
    static std::once_flag registered;
    std::call_once(registered, []() { cmark_gfm_core_extensions_ensure_registered(); });

    cmark_parser *parser = cmark_parser_new(CMARK_OPT_DEFAULT);
    if (!parser)
        return renderBundled(markdown);

    for (const char *name : {"table", "strikethrough", "autolink", "tasklist"}) {
        if (cmark_syntax_extension *ext = cmark_find_syntax_extension(name))
            cmark_parser_attach_syntax_extension(parser, ext);
    }

    const QByteArray utf8 = markdown.toUtf8();
    cmark_parser_feed(parser, utf8.constData(), static_cast<size_t>(utf8.size()));
    cmark_node *document = cmark_parser_finish(parser);

    QString html;
    if (document) {
        if (char *raw = cmark_render_html(document, CMARK_OPT_DEFAULT, nullptr)) {
            html = QString::fromUtf8(raw);
            std::free(raw); // alocação via malloc do cmark
        }
    }

    cmark_parser_free(parser);
    if (document)
        cmark_node_free(document);
    return html;
}
#endif

} // namespace

QString MarkdownRenderer::toHtml(const QString &markdown)
{
#ifdef MDLITE_HAVE_CMARK_GFM
    return renderWithCMarkGfm(markdown);
#else
    return renderBundled(markdown);
#endif
}

bool MarkdownRenderer::usingCMarkGfm()
{
#ifdef MDLITE_HAVE_CMARK_GFM
    return true;
#else
    return false;
#endif
}
