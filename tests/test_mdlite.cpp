#include "DocumentStats.h"
#include "MarkdownRenderer.h"

#include <QTest>

// Um único executável de testes para o renderer e para as estatísticas.
// O CMake roda este binário duas vezes no CI: com cmark-gfm e com o
// renderer embutido (fallback), garantindo os dois caminhos.

class TestMdLite : public QObject {
    Q_OBJECT
private slots:
    void heading()
    {
        QVERIFY(MarkdownRenderer::toHtml(QStringLiteral("# Título\n")).contains(QStringLiteral("<h1>Título</h1>")));
    }

    void boldAndItalic()
    {
        const QString html = MarkdownRenderer::toHtml(QStringLiteral("**negrito** e *itálico*\n"));
        QVERIFY(html.contains(QStringLiteral("<strong>negrito</strong>")));
        QVERIFY(html.contains(QStringLiteral("<em>itálico</em>")));
    }

    void strikethrough()
    {
        QVERIFY(MarkdownRenderer::toHtml(QStringLiteral("~~riscado~~\n"))
                    .contains(QStringLiteral("<del>riscado</del>")));
    }

    void codeFence()
    {
        const QString html = MarkdownRenderer::toHtml(QStringLiteral("```cpp\nint x = 1;\n```\n"));
        QVERIFY(html.contains(QStringLiteral("<code")));
        QVERIFY(html.contains(QStringLiteral("int x = 1;")));
    }

    void linkAndImage()
    {
        const QString html = MarkdownRenderer::toHtml(
            QStringLiteral("[site](https://example.com) ![foto](img.png)\n"));
        QVERIFY(html.contains(QStringLiteral("href=\"https://example.com\"")));
        QVERIFY(html.contains(QStringLiteral("<img src=\"img.png\"")));
    }

    void list()
    {
        const QString html = MarkdownRenderer::toHtml(QStringLiteral("- um\n- dois\n"));
        QVERIFY(html.contains(QStringLiteral("<li>um</li>")));
        QVERIFY(html.contains(QStringLiteral("<li>dois</li>")));
    }

    void table()
    {
        // Só renderiza como tabela com a extensão "table" do cmark-gfm
        // anexada (ou com o parser embutido) -- protege a fiação das extensões.
        const QString html = MarkdownRenderer::toHtml(
            QStringLiteral("| a | b |\n|---|---|\n| 1 | 2 |\n"));
        QVERIFY2(html.contains(QStringLiteral("<table>")), qPrintable(html));
        QVERIFY(html.contains(QStringLiteral("<td>1</td>")));
        QVERIFY(html.contains(QStringLiteral("<td>2</td>")));
    }

    void rawHtmlIsEscaped()
    {
        // Invariante de segurança nos dois motores: HTML puro nunca vira
        // markup executável no preview. O cmark-gfm (modo safe) substitui
        // por "<!-- raw HTML omitted -->"; o renderer embutido escapa.
        const QString html = MarkdownRenderer::toHtml(
            QStringLiteral("<script>alert(1)</script>\n"));
        QVERIFY(!html.contains(QStringLiteral("<script>")));
        QVERIFY(!html.contains(QStringLiteral("<script>alert(1)</script>")));
        if (!MarkdownRenderer::usingCMarkGfm())
            QVERIFY(html.contains(QStringLiteral("&lt;script&gt;")));
    }

    void emptyDocument()
    {
        QCOMPARE(MarkdownRenderer::toHtml(QString()).trimmed(), QString());
    }

    void statsEmpty()
    {
        const auto stats = mdlite::computeDocumentStats(QString());
        QCOMPARE(stats.words, 0);
        QCOMPARE(stats.lines, 0);
        QCOMPARE(stats.characters, 0);
        QCOMPARE(stats.readingMinutes, 0);
    }

    void statsBasic()
    {
        const auto stats = mdlite::computeDocumentStats(QStringLiteral("one two\nthree"));
        QCOMPARE(stats.words, 3);
        QCOMPARE(stats.lines, 2);
        QCOMPARE(stats.characters, 13);
        QCOMPARE(stats.readingMinutes, 1);
    }

    void statsTrailingNewline()
    {
        const auto stats = mdlite::computeDocumentStats(QStringLiteral("linha\n"));
        QCOMPARE(stats.words, 1);
        QCOMPARE(stats.lines, 1);
    }

    void statsReadingTime()
    {
        QStringList words;
        words.reserve(210);
        for (int i = 0; i < 210; ++i)
            words.append(QStringLiteral("palavra"));
        const auto stats = mdlite::computeDocumentStats(words.join(QLatin1Char(' ')));
        QCOMPARE(stats.words, 210);
        QCOMPARE(stats.readingMinutes, 2); // teto de 210 / 200
    }
};

QTEST_MAIN(TestMdLite)
#include "test_mdlite.moc"
