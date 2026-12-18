#include "MainWindow.h"

#include "DocumentStats.h"
#include "MarkdownHighlighter.h"
#include "MarkdownRenderer.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QDir>
#include <QDropEvent>
#include <QEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QSettings>
#include <QSplitter>
#include <QStatusBar>
#include <QTextBrowser>
#include <QTextOption>
#include <QTextCursor>
#include <QTextDocument>
#include <QTimer>
#include <QToolBar>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>

namespace {

bool isMarkdownPath(const QString &path)
{
    const QString lower = path.toLower();
    return lower.endsWith(QStringLiteral(".md"))
           || lower.endsWith(QStringLiteral(".markdown"))
           || lower.endsWith(QStringLiteral(".txt"));
}

QString fileDisplayName(const QString &path)
{
    return path.isEmpty() ? QStringLiteral("Sem título")
                          : QFileInfo(path).fileName();
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("MdLite"));
    resize(1024, 640);

    // --- Área central: editor | preview -----------------------------------
    auto *central = new QWidget(this);
    auto *centralLayout = new QVBoxLayout(central);
    centralLayout->setContentsMargins(0, 0, 0, 0);
    centralLayout->setSpacing(0);

    m_splitter = new QSplitter(Qt::Horizontal, central);

    m_editor = new QPlainTextEdit(m_splitter);
    m_editor->setLineWrapMode(QPlainTextEdit::WidgetWidth);
    m_editor->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    const QFont fixedFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    m_editor->setFont(fixedFont);
    m_editor->setTabStopDistance(QFontMetrics(fixedFont).horizontalAdvance(QStringLiteral("    ")));
    m_editor->setPlaceholderText(QStringLiteral("Escreva Markdown aqui… (Ctrl+O para abrir um arquivo.md)"));

    m_highlighter = new MarkdownHighlighter(m_editor->document());

    m_preview = new QTextBrowser(m_splitter);
    m_preview->setReadOnly(true);
    m_preview->setOpenExternalLinks(true);
    m_preview->setPlaceholderText(QStringLiteral("O preview aparece aqui."));

    m_splitter->addWidget(m_editor);
    m_splitter->addWidget(m_preview);
    m_splitter->setStretchFactor(0, 1);
    m_splitter->setStretchFactor(1, 1);
    m_splitter->setChildrenCollapsible(false);
    m_splitter->setSizes({512, 512});
    centralLayout->addWidget(m_splitter, 1);

    // --- Barra de localização (oculta até Ctrl+F) --------------------------
    m_findBar = new QWidget(central);
    auto *findLayout = new QHBoxLayout(m_findBar);
    findLayout->setContentsMargins(8, 4, 8, 4);
    findLayout->addWidget(new QLabel(QStringLiteral("Localizar:"), m_findBar));

    m_findEdit = new QLineEdit(m_findBar);
    m_findEdit->setPlaceholderText(QStringLiteral("Texto a procurar"));
    m_findEdit->installEventFilter(this);
    findLayout->addWidget(m_findEdit, 1);

    m_findStatus = new QLabel(m_findBar);
    findLayout->addWidget(m_findStatus);

    auto *prevButton = new QPushButton(QStringLiteral("Anterior"), m_findBar);
    auto *nextButton = new QPushButton(QStringLiteral("Próximo"), m_findBar);
    auto *closeButton = new QPushButton(QStringLiteral("Fechar"), m_findBar);
    findLayout->addWidget(prevButton);
    findLayout->addWidget(nextButton);
    findLayout->addWidget(closeButton);
    m_findBar->setVisible(false);
    centralLayout->addWidget(m_findBar);

    setCentralWidget(central);
    m_editor->installEventFilter(this);
    m_preview->installEventFilter(this);

    // --- Timer do preview (debounce: não renderiza a cada tecla) ----------
    m_previewTimer = new QTimer(this);
    m_previewTimer->setSingleShot(true);
    m_previewTimer->setInterval(150);
    connect(m_previewTimer, &QTimer::timeout, this, [this]() { renderPreview(); });

    connect(m_editor, &QPlainTextEdit::textChanged, this, [this]() {
        m_previewTimer->start();
        updateStatsAndTitle();
    });
    connect(m_editor->document(), &QTextDocument::modificationChanged, this,
            [this](bool) { updateStatsAndTitle(); });

    connect(prevButton, &QPushButton::clicked, this, [this]() { findNext(true); });
    connect(nextButton, &QPushButton::clicked, this, [this]() { findNext(false); });
    connect(closeButton, &QPushButton::clicked, this, [this]() { hideFindBar(); });
    connect(m_findEdit, &QLineEdit::textChanged, this, [this](const QString &text) {
        if (!text.isEmpty())
            findNext(false);
        updateFindStatus(text);
    });
    connect(m_findEdit, &QLineEdit::returnPressed, this, [this]() { findNext(false); });

    // --- Ações (menu + barra de ferramentas compartilham os mesmos QAction)
    auto *viewGroup = new QActionGroup(this);
    viewGroup->setExclusive(true);

    auto makeViewAction = [this, viewGroup](const QString &text, const QString &iconName,
                                            ViewMode mode, const QKeySequence &shortcut) {
        QAction *action = new QAction(text, this);
        if (!iconName.isEmpty())
            action->setIcon(QIcon::fromTheme(iconName));
        action->setCheckable(true);
        action->setShortcut(shortcut);
        action->setData(static_cast<int>(mode));
        viewGroup->addAction(action);
        connect(action, &QAction::triggered, this, [this, action]() {
            applyViewMode(static_cast<ViewMode>(action->data().toInt()));
        });
        return action;
    };

    m_editorAction = makeViewAction(QStringLiteral("Somente editor"), QStringLiteral("accessories-text-editor"),
                                    ViewMode::Editor, QKeySequence(QStringLiteral("Ctrl+1")));
    m_splitAction = makeViewAction(QStringLiteral("Editor + preview"), QStringLiteral("view-split-left-right"),
                                   ViewMode::Split, QKeySequence(QStringLiteral("Ctrl+2")));
    m_previewAction = makeViewAction(QStringLiteral("Somente preview"), QStringLiteral("text-html"),
                                     ViewMode::Preview, QKeySequence(QStringLiteral("Ctrl+3")));

    auto *newAction = new QAction(QIcon::fromTheme(QStringLiteral("document-new")),
                                  QStringLiteral("&Novo"), this);
    newAction->setShortcut(QKeySequence::New);
    connect(newAction, &QAction::triggered, this, [this]() { newDocument(); });

    auto *openAction = new QAction(QIcon::fromTheme(QStringLiteral("document-open")),
                                   QStringLiteral("&Abrir…"), this);
    openAction->setShortcut(QKeySequence::Open);
    connect(openAction, &QAction::triggered, this, [this]() { openDocument(); });

    auto *saveAction = new QAction(QIcon::fromTheme(QStringLiteral("document-save")),
                                   QStringLiteral("&Salvar"), this);
    saveAction->setShortcut(QKeySequence::Save);
    connect(saveAction, &QAction::triggered, this, [this]() { saveDocument(); });

    auto *saveAsAction = new QAction(QIcon::fromTheme(QStringLiteral("document-save-as")),
                                     QStringLiteral("Salvar &como…"), this);
    saveAsAction->setShortcut(QKeySequence::SaveAs);
    connect(saveAsAction, &QAction::triggered, this, [this]() { saveDocumentAs(); });

    auto *quitAction = new QAction(QStringLiteral("&Sair"), this);
    quitAction->setShortcut(QKeySequence::Quit);
    connect(quitAction, &QAction::triggered, this, [this]() { close(); });

    auto *findAction = new QAction(QIcon::fromTheme(QStringLiteral("edit-find")),
                                   QStringLiteral("&Localizar"), this);
    findAction->setShortcut(QKeySequence::Find);
    connect(findAction, &QAction::triggered, this, [this]() { showFindBar(); });

    auto *findNextAction = new QAction(QStringLiteral("Localizar próximo"), this);
    findNextAction->setShortcut(QKeySequence::FindNext);
    connect(findNextAction, &QAction::triggered, this, [this]() { showFindBar(); findNext(false); });

    auto *findPrevAction = new QAction(QStringLiteral("Localizar anterior"), this);
    findPrevAction->setShortcut(QKeySequence::FindPrevious);
    connect(findPrevAction, &QAction::triggered, this, [this]() { showFindBar(); findNext(true); });

    auto *zoomInAction = new QAction(QStringLiteral("Aumentar fonte"), this);
    zoomInAction->setShortcut(QKeySequence::ZoomIn);
    connect(zoomInAction, &QAction::triggered, this, [this]() { m_editor->zoomIn(1); });

    auto *zoomOutAction = new QAction(QStringLiteral("Diminuir fonte"), this);
    zoomOutAction->setShortcut(QKeySequence::ZoomOut);
    connect(zoomOutAction, &QAction::triggered, this, [this]() { m_editor->zoomOut(1); });

    auto *aboutAction = new QAction(QStringLiteral("&Sobre o MdLite"), this);
    connect(aboutAction, &QAction::triggered, this, [this]() {
        const QString renderer = MarkdownRenderer::usingCMarkGfm()
                                     ? QStringLiteral("cmark-gfm (biblioteca do sistema)")
                                     : QStringLiteral("renderer embutido");
        QMessageBox::about(this, QStringLiteral("Sobre o MdLite"),
                           QStringLiteral("<b>MdLite</b> %1<br><br>"
                                          "Editor de Markdown minimalista para Linux.<br>"
                                          "Renderizador do preview: %2<br><br>"
                                          "Atalhos: Ctrl+N novo, Ctrl+O abrir, Ctrl+S salvar, "
                                          "Ctrl+F localizar, Ctrl+1/2/3 alternar o modo de exibição.")
                               .arg(QCoreApplication::applicationVersion(), renderer));
    });

    // --- Barra de ferramentas ----------------------------------------------
    QToolBar *toolBar = addToolBar(QStringLiteral("Principal"));
    toolBar->setObjectName(QStringLiteral("mainToolBar"));
    toolBar->setMovable(false);
    toolBar->setIconSize(QSize(18, 18));
    toolBar->addAction(newAction);
    toolBar->addAction(openAction);
    toolBar->addAction(saveAction);
    toolBar->addAction(saveAsAction);
    toolBar->addSeparator();
    toolBar->addAction(findAction);
    toolBar->addSeparator();

    // Botões de modo: mesmos QAction do menu Visualizar e dos atalhos
    // Ctrl+1/2/3; o QActionGroup exclusivo mantém um só marcado.
    toolBar->addAction(m_editorAction);
    toolBar->addAction(m_splitAction);
    toolBar->addAction(m_previewAction);

    // --- Menus ---------------------------------------------------------------
    QMenu *fileMenu = menuBar()->addMenu(QStringLiteral("&Arquivo"));
    fileMenu->addAction(newAction);
    fileMenu->addAction(openAction);
    fileMenu->addAction(saveAction);
    fileMenu->addAction(saveAsAction);
    fileMenu->addSeparator();
    fileMenu->addAction(quitAction);

    QMenu *editMenu = menuBar()->addMenu(QStringLiteral("&Editar"));
    editMenu->addAction(findAction);
    editMenu->addAction(findNextAction);
    editMenu->addAction(findPrevAction);
    editMenu->addSeparator();
    editMenu->addAction(zoomInAction);
    editMenu->addAction(zoomOutAction);

    QMenu *viewMenu = menuBar()->addMenu(QStringLiteral("&Visualizar"));
    viewMenu->addAction(m_editorAction);
    viewMenu->addAction(m_splitAction);
    viewMenu->addAction(m_previewAction);

    QMenu *helpMenu = menuBar()->addMenu(QStringLiteral("A&juda"));
    helpMenu->addAction(aboutAction);

    // --- Barra de status -----------------------------------------------------
    m_statsLabel = new QLabel(this);
    m_fileStateLabel = new QLabel(this);
    statusBar()->addWidget(m_statsLabel);
    statusBar()->addPermanentWidget(m_fileStateLabel);
    statusBar()->setSizeGripEnabled(true);

    setViewMode(ViewMode::Split);
    updateStatsAndTitle();
    renderPreview();
    m_editor->setFocus();

    // Restaura a geometria da última sessão (se houver).
    QSettings settings;
    const QByteArray geometry = settings.value(QStringLiteral("geometry")).toByteArray();
    if (!geometry.isEmpty())
        restoreGeometry(geometry);
    const QByteArray state = settings.value(QStringLiteral("windowState")).toByteArray();
    if (!state.isEmpty())
        restoreState(state);
}

// ---------------------------------------------------------------------------
// Arquivo
// ---------------------------------------------------------------------------

bool MainWindow::openFile(const QString &path)
{
    if (m_editor->document()->isModified() && !confirmDiscardChanges())
        return false;

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::critical(this, QStringLiteral("Erro ao abrir"),
                              QStringLiteral("Não foi possível abrir \"%1\":\n%2")
                                  .arg(path, file.errorString()));
        return false;
    }

    const QString content = QString::fromUtf8(file.readAll());
    m_editor->setPlainText(content);
    m_editor->document()->clearUndoRedoStacks();
    m_editor->document()->setModified(false);
    m_currentFile = QFileInfo(path).absoluteFilePath();

    updateStatsAndTitle();
    renderPreview();
    m_editor->setFocus();
    return true;
}

void MainWindow::newDocument()
{
    if (m_editor->document()->isModified() && !confirmDiscardChanges())
        return;

    m_editor->clear();
    m_editor->document()->clearUndoRedoStacks();
    m_editor->document()->setModified(false);
    m_currentFile.clear();

    updateStatsAndTitle();
    renderPreview();
    m_editor->setFocus();
}

void MainWindow::openDocument()
{
    const QString startDir = m_currentFile.isEmpty()
                                 ? QDir::homePath()
                                 : QFileInfo(m_currentFile).absolutePath();
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Abrir arquivo Markdown"), startDir,
        QStringLiteral("Markdown (*.md *.markdown *.txt);;Todos os arquivos (*)"));
    if (!path.isEmpty())
        openFile(path);
}

bool MainWindow::saveDocument()
{
    if (m_currentFile.isEmpty())
        return saveDocumentAs();
    return saveToFile(m_currentFile);
}

bool MainWindow::saveDocumentAs()
{
    const QString startDir = m_currentFile.isEmpty()
                                 ? QDir::homePath()
                                 : QFileInfo(m_currentFile).absolutePath();
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("Salvar como"), startDir + QStringLiteral("/sem-titulo.md"),
        QStringLiteral("Markdown (*.md *.markdown);;Texto (*.txt);;Todos os arquivos (*)"));
    if (path.isEmpty())
        return false;
    const QString finalPath = (QFileInfo(path).suffix().isEmpty()
                                   && !path.endsWith(QStringLiteral(".txt")))
                                  ? path + QStringLiteral(".md")
                                  : path;
    return saveToFile(finalPath);
}

bool MainWindow::saveToFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QMessageBox::critical(this, QStringLiteral("Erro ao salvar"),
                              QStringLiteral("Não foi possível salvar \"%1\":\n%2")
                                  .arg(path, file.errorString()));
        return false;
    }

    const QByteArray data = m_editor->toPlainText().toUtf8();
    if (file.write(data) != data.size()) {
        QMessageBox::critical(this, QStringLiteral("Erro ao salvar"),
                              QStringLiteral("Falha ao escrever \"%1\":\n%2")
                                  .arg(path, file.errorString()));
        return false;
    }
    file.close();

    m_currentFile = QFileInfo(path).absoluteFilePath();
    m_editor->document()->setModified(false);
    updateStatsAndTitle();
    renderPreview(); // atualiza a base de URLs das imagens locais
    return true;
}

bool MainWindow::confirmDiscardChanges()
{
    QMessageBox box(this);
    box.setWindowTitle(QStringLiteral("Alterações não salvas"));
    box.setIcon(QMessageBox::Question);
    box.setText(QStringLiteral("Há alterações não salvas em \"%1\".")
                    .arg(fileDisplayName(m_currentFile)));
    box.setInformativeText(QStringLiteral("Deseja salvar antes de continuar?"));
    box.setStandardButtons(QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    box.setDefaultButton(QMessageBox::Save);
    box.button(QMessageBox::Save)->setText(QStringLiteral("Salvar"));
    box.button(QMessageBox::Discard)->setText(QStringLiteral("Descartar"));
    box.button(QMessageBox::Cancel)->setText(QStringLiteral("Cancelar"));

    switch (box.exec()) {
    case QMessageBox::Save:
        return saveDocument();
    case QMessageBox::Discard:
        return true;
    default:
        return false;
    }
}

// ---------------------------------------------------------------------------
// Preview, estatísticas, título
// ---------------------------------------------------------------------------

QString MainWindow::previewHtml(const QString &bodyHtml) const
{
    // Cores da paleta do sistema: o preview segue o tema claro/escuro do KDE.
    const QPalette pal = palette();
    const QString base = pal.color(QPalette::Base).name(QColor::HexRgb);
    const QString text = pal.color(QPalette::Text).name(QColor::HexRgb);
    const QString alt = pal.color(QPalette::AlternateBase).name(QColor::HexRgb);
    const QString link = pal.color(QPalette::Link).name(QColor::HexRgb);
    const QString muted = pal.color(QPalette::Disabled, QPalette::Text).name(QColor::HexRgb);
    const QString border = pal.color(QPalette::Mid).name(QColor::HexRgb);

    const QString css = QStringLiteral(
                            "body { font-family: sans-serif; font-size: 11pt; color: %1; "
                            "background: %2; margin: 16px; } "
                            "a { color: %3; } "
                            "code { font-family: monospace; background: %4; } "
                            "pre { font-family: monospace; background: %4; padding: 8px; } "
                            "blockquote { color: %5; margin-left: 16px; } "
                            "table { border-collapse: collapse; } "
                            "td, th { border: 1px solid %6; padding: 4px 8px; }")
                            .arg(text, base, link, alt, muted, border);

    return QStringLiteral("<!DOCTYPE html><html><head><meta charset=\"utf-8\"/>"
                          "<style>%1</style></head><body>%2</body></html>")
        .arg(css, bodyHtml);
}

void MainWindow::renderPreview()
{
    // Imagens locais relativas ao arquivo aberto.
    const QString baseDir = m_currentFile.isEmpty()
                                ? QDir::currentPath()
                                : QFileInfo(m_currentFile).absolutePath();
    m_preview->document()->setBaseUrl(QUrl::fromLocalFile(baseDir + QLatin1Char('/')));

    // Preserva a rolagem enquanto o usuário digita.
    const int vScroll = m_preview->verticalScrollBar()->value();
    const int hScroll = m_preview->horizontalScrollBar()->value();

    m_preview->setHtml(previewHtml(MarkdownRenderer::toHtml(m_editor->toPlainText())));

    m_preview->verticalScrollBar()->setValue(vScroll);
    m_preview->horizontalScrollBar()->setValue(hScroll);
}

void MainWindow::updateStatsAndTitle()
{
    const mdlite::DocumentStats stats = mdlite::computeDocumentStats(m_editor->toPlainText());
    m_statsLabel->setText(
        QStringLiteral("%1 palavras  •  %2 linhas  •  %3 caracteres  •  ~%4 min de leitura")
            .arg(stats.words)
            .arg(stats.lines)
            .arg(stats.characters)
            .arg(stats.readingMinutes));

    const bool modified = m_editor->document()->isModified();
    setWindowTitle(QStringLiteral("%1%2 — MdLite")
                       .arg(modified ? QStringLiteral("*") : QString(),
                            fileDisplayName(m_currentFile)));
    updateModifiedLabel();
}

void MainWindow::updateModifiedLabel()
{
    if (m_editor->document()->isModified())
        m_fileStateLabel->setText(QStringLiteral("● Alterações não salvas"));
    else if (!m_currentFile.isEmpty())
        m_fileStateLabel->setText(QStringLiteral("Salvo"));
    else
        m_fileStateLabel->setText(QStringLiteral("Novo documento"));
}

// ---------------------------------------------------------------------------
// Modos de exibição
// ---------------------------------------------------------------------------

void MainWindow::setViewMode(ViewMode mode)
{
    m_viewMode = mode;
    if (QAction *active = (mode == ViewMode::Editor   ? m_editorAction
                           : mode == ViewMode::Split ? m_splitAction
                                                     : m_previewAction))
        active->setChecked(true);
    applyViewMode(mode);
}

void MainWindow::applyViewMode(ViewMode mode)
{
    m_viewMode = mode;
    m_editor->setVisible(mode != ViewMode::Preview);
    m_preview->setVisible(mode != ViewMode::Editor);
    if (mode == ViewMode::Preview)
        renderPreview();
    if (mode != ViewMode::Preview)
        m_editor->setFocus();
}

// ---------------------------------------------------------------------------
// Localização
// ---------------------------------------------------------------------------

void MainWindow::showFindBar()
{
    m_findBar->setVisible(true);
    m_findEdit->setFocus();
    m_findEdit->selectAll();
}

void MainWindow::hideFindBar()
{
    m_findBar->setVisible(false);
    m_editor->setFocus();
}

int MainWindow::countOccurrences(const QString &needle) const
{
    if (needle.isEmpty())
        return 0;
    int count = 0;
    int pos = 0;
    while (true) {
        const QTextCursor found = m_editor->document()->find(needle, pos);
        if (found.isNull())
            break;
        ++count;
        const int nextPos = found.position() + needle.size();
        if (nextPos <= pos)
            break;
        pos = nextPos;
    }
    return count;
}

void MainWindow::updateFindStatus(const QString &needle)
{
    if (needle.isEmpty()) {
        m_findStatus->clear();
        return;
    }
    const int count = countOccurrences(needle);
    if (count == 0)
        m_findStatus->setText(QStringLiteral("Não encontrado"));
    else if (count == 1)
        m_findStatus->setText(QStringLiteral("1 ocorrência"));
    else
        m_findStatus->setText(QStringLiteral("%1 ocorrências").arg(count));
}

void MainWindow::findNext(bool backward)
{
    const QString needle = m_findEdit->text();
    if (needle.isEmpty()) {
        updateFindStatus(needle);
        return;
    }

    const auto flags = backward ? QTextDocument::FindBackward : QTextDocument::FindFlags();
    bool found = m_editor->find(needle, flags);
    if (!found) {
        // Envolve: continua do início/fim do documento.
        QTextCursor cursor = m_editor->textCursor();
        if (backward)
            cursor.movePosition(QTextCursor::End);
        else
            cursor.movePosition(QTextCursor::Start);
        m_editor->setTextCursor(cursor);
        found = m_editor->find(needle, flags);
    }

    updateFindStatus(needle);
    m_editor->setFocus();
}

// ---------------------------------------------------------------------------
// Eventos
// ---------------------------------------------------------------------------

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (m_editor->document()->isModified() && !confirmDiscardChanges()) {
        event->ignore();
        return;
    }

    QSettings settings;
    settings.setValue(QStringLiteral("geometry"), saveGeometry());
    settings.setValue(QStringLiteral("windowState"), saveState());
    event->accept();
}

bool MainWindow::event(QEvent *event)
{
    // Tema claro/escuro trocou no sistema: recrie o destaque e o preview
    // com as cores novas da paleta.
    if (event->type() == QEvent::ApplicationPaletteChange) {
        delete m_highlighter;
        m_highlighter = new MarkdownHighlighter(m_editor->document());
        renderPreview();
    }
    return QMainWindow::event(event);
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_findEdit && event->type() == QEvent::KeyPress) {
        auto *key = static_cast<QKeyEvent *>(event);
        if (key->key() == Qt::Key_Escape) {
            hideFindBar();
            return true;
        }
    }

    const bool isDrag = event->type() == QEvent::DragEnter || event->type() == QEvent::DragMove;
    const bool isDrop = event->type() == QEvent::Drop;
    if ((watched == m_editor || watched == m_preview) && (isDrag || isDrop)) {
        auto *dragEvent = static_cast<QDropEvent *>(event);
        const QMimeData *mime = dragEvent->mimeData();
        if (mime->hasUrls()) {
            const QUrl url = mime->urls().first();
            const QString path = url.toLocalFile();
            if (url.isLocalFile() && isMarkdownPath(path)) {
                if (isDrag) {
                    dragEvent->acceptProposedAction();
                } else {
                    dragEvent->acceptProposedAction();
                    openFile(path);
                }
                return true;
            }
        }
    }

    return QMainWindow::eventFilter(watched, event);
}
