#include "MarkdownHighlighter.h"

#include <QGuiApplication>
#include <QPalette>

MarkdownHighlighter::MarkdownHighlighter(QTextDocument *document)
    : QSyntaxHighlighter(document)
{
    const QPalette palette = QGuiApplication::palette();

    QTextCharFormat heading;
    heading.setFontWeight(QFont::Bold);
    heading.setForeground(palette.color(QPalette::Link));

    QTextCharFormat bold;
    bold.setFontWeight(QFont::Bold);

    QTextCharFormat italic;
    italic.setFontItalic(true);

    QTextCharFormat strike;
    strike.setFontStrikeOut(true);

    QTextCharFormat code;
    code.setForeground(palette.color(QPalette::Text));
    code.setBackground(palette.color(QPalette::AlternateBase));
    code.setFontFamilies({QStringLiteral("monospace")});

    QTextCharFormat link;
    link.setForeground(palette.color(QPalette::Link));
    link.setFontUnderline(true);

    QTextCharFormat quote;
    quote.setFontItalic(true);
    quote.setForeground(palette.color(QPalette::Disabled, QPalette::Text));

    QTextCharFormat marker;
    marker.setFontWeight(QFont::Bold);
    marker.setForeground(palette.color(QPalette::Highlight));

    m_codeBlockFormat = code;
    m_codeBlockFormat.setBackground(palette.color(QPalette::AlternateBase));

    m_rules = {
        {QRegularExpression(QStringLiteral(R"(^#{1,6}\s+.*$)")), heading, 0},
        {QRegularExpression(QStringLiteral(R"((\*\*|__)(.+?)\1)")), bold, 0},
        // Itálico: só asteriscos/subtrace isolados -- (?<!\*)\*(?!\*) evita
        // casar o miolo de **negrito** como itálico.
        {QRegularExpression(QStringLiteral(
             R"((?:(?<!\*)\*(?!\*).+?(?<!\*)\*(?!\*)|(?<![A-Za-z0-9_])_(?!_).+?(?<!_)_(?!_)))")),
         italic, 0},
        {QRegularExpression(QStringLiteral(R"(~~(.+?)~~)")), strike, 1},
        {QRegularExpression(QStringLiteral(R"(`[^`\n]+`)")), code, 0},
        {QRegularExpression(QStringLiteral(R"(\[[^\]\n]+\]\([^)\n]+\))")), link, 0},
        {QRegularExpression(QStringLiteral(R"(^\s*>\s+.*$)")), quote, 0},
        {QRegularExpression(QStringLiteral(R"(^(\s*(?:[-*+]|\d+[.)])\s+)")), marker, 1},
    };
}

void MarkdownHighlighter::highlightBlock(const QString &text)
{
    // Bloco de código cercado: estado 1 = dentro da cerca ```.
    // Deve rodar antes das regras inline para não grifar o conteúdo.
    if (text.trimmed().startsWith(QStringLiteral("```"))) {
        setFormat(0, text.length(), m_codeBlockFormat);
        setCurrentBlockState(previousBlockState() == 1 ? 0 : 1);
        return;
    }
    if (previousBlockState() == 1) {
        setFormat(0, text.length(), m_codeBlockFormat);
        return;
    }

    for (const Rule &rule : m_rules) {
        QRegularExpressionMatchIterator it = rule.pattern.globalMatch(text);
        while (it.hasNext()) {
            const QRegularExpressionMatch match = it.next();
            const int start = match.capturedStart(rule.captureGroup);
            const int length = match.capturedLength(rule.captureGroup);
            if (start >= 0 && length > 0)
                setFormat(start, length, rule.format);
            if (length == 0)
                break; // evita loop em casamento vazio
        }
    }
}
