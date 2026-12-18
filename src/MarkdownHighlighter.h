#pragma once

#include <QRegularExpression>
#include <QSyntaxHighlighter>
#include <QVector>

// Destaque leve de sintaxe Markdown sobre o QPlainTextEdit.
// Cores vêm da paleta atual (tema claro/escuro do sistema), nunca fixas.
class MarkdownHighlighter : public QSyntaxHighlighter {
    Q_OBJECT
public:
    explicit MarkdownHighlighter(QTextDocument *document);

protected:
    void highlightBlock(const QString &text) override;

private:
    struct Rule {
        QRegularExpression pattern;
        QTextCharFormat format;
        int captureGroup = 0; // 0 = casamento inteiro
    };
    QVector<Rule> m_rules;
    QTextCharFormat m_codeBlockFormat;
};
