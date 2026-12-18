#pragma once

#include <QMainWindow>

class QCloseEvent;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QSplitter;
class QTextBrowser;
class QTimer;
class MarkdownHighlighter;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

    // Abre um arquivo (usado pela CLI e por arrastar-e-soltar). Retorna
    // false se o usuário cancelar ou se a leitura falhar.
    bool openFile(const QString &path);

protected:
    void closeEvent(QCloseEvent *event) override;
    bool event(QEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    enum class ViewMode { Editor, Split, Preview };

    // Ações de arquivo ------------------------------------------------------
    void newDocument();
    void openDocument();
    bool saveDocument();
    bool saveDocumentAs();
    bool saveToFile(const QString &path);
    bool confirmDiscardChanges();

    // Preview / estatísticas / estado --------------------------------------
    void renderPreview();
    QString previewHtml(const QString &bodyHtml) const;
    void updateStatsAndTitle();
    void updateModifiedLabel();
    void setViewMode(ViewMode mode);
    void applyViewMode(ViewMode mode);

    // Localização ------------------------------------------------------------
    void showFindBar();
    void hideFindBar();
    void findNext(bool backward);
    void updateFindStatus(const QString &needle);
    int countOccurrences(const QString &needle) const;

    QPlainTextEdit *m_editor = nullptr;
    QTextBrowser *m_preview = nullptr;
    QSplitter *m_splitter = nullptr;
    QTimer *m_previewTimer = nullptr;
    MarkdownHighlighter *m_highlighter = nullptr;

    QLabel *m_statsLabel = nullptr;
    QLabel *m_fileStateLabel = nullptr;

    QWidget *m_findBar = nullptr;
    QLineEdit *m_findEdit = nullptr;
    QLabel *m_findStatus = nullptr;

    QAction *m_editorAction = nullptr;
    QAction *m_splitAction = nullptr;
    QAction *m_previewAction = nullptr;

    QString m_currentFile;
    ViewMode m_viewMode = ViewMode::Split;
};
