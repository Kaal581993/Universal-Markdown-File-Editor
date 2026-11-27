#include "mainwindow.h"
#include "documentview.h"
#include "editor.h"

#include <QActionGroup>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QIcon>
#include <QInputDialog>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QSettings>
#include <QSignalBlocker>
#include <QStatusBar>
#include <QStyle>
#include <QTabWidget>
#include <QTextBlock>
#include <QToolBar>
#include <QVBoxLayout>
#include <functional>

MainWindow::MainWindow(bool persistSettings, QWidget *parent)
    : QMainWindow(parent), systemPalette_(qApp->palette()), lastDirectory_(QDir::homePath()),
      persistSettings_(persistSettings)
{
    setObjectName(QStringLiteral("markleafWindow"));
    setWindowTitle(QStringLiteral("Markleaf"));
    setWindowIcon(QIcon(QStringLiteral(":/assets/markleaf.svg")));
    setMinimumSize(880, 560);
    resize(1320, 850);
    setAcceptDrops(true);
    auto *central = new QWidget(this);
    auto *layout = new QVBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    tabs_ = new QTabWidget(central);
    tabs_->setObjectName(QStringLiteral("documentTabs"));
    tabs_->setTabsClosable(true);
    tabs_->setMovable(true);
    tabs_->setDocumentMode(true);
    layout->addWidget(tabs_, 1);
    buildFindBar(layout);
    setCentralWidget(central);
    buildPanels();
    buildActions();
    statusBar()->setSizeGripEnabled(true);
    fileStatus_ = new QLabel(QStringLiteral("Ready"), this);
    position_ = new QLabel(this);
    statusBar()->addWidget(fileStatus_, 1);
    statusBar()->addPermanentWidget(position_);
    statusTimer_.setSingleShot(true);
    statusTimer_.setInterval(300);
    connect(&statusTimer_, &QTimer::timeout, this, [this] { updateStatus(); updateOutline(); });
    connect(tabs_, &QTabWidget::currentChanged, this, &MainWindow::onCurrentChanged);
    connect(tabs_, &QTabWidget::tabCloseRequested, this, &MainWindow::closeTab);
    if (persistSettings_) {
        QSettings settings;
        appearance_ = settings.value(QStringLiteral("appearance"), appearance_).toString();
        lastDirectory_ = settings.value(QStringLiteral("lastDirectory"), lastDirectory_).toString();
        recentFiles_ = settings.value(QStringLiteral("recentFiles")).toStringList().mid(0, 10);
        restoreGeometry(settings.value(QStringLiteral("geometry")).toByteArray());
    }
    updateRecentMenu();
    applyAppearance();
}

MainWindow::~MainWindow()
{
    // Destroy text documents before their shared syntax repository.
    statusTimer_.stop();
    tabs_->disconnect(this);
    delete takeCentralWidget();
    applyingAppearance_ = true;
    qApp->setPalette(systemPalette_);
}

DocumentView *MainWindow::currentDocument() const
{
    return qobject_cast<DocumentView *>(tabs_->currentWidget());
}

void MainWindow::buildActions()
{
    auto *file = menuBar()->addMenu(QStringLiteral("&File"));
    auto *edit = menuBar()->addMenu(QStringLiteral("&Edit"));
    auto *format = menuBar()->addMenu(QStringLiteral("F&ormat"));
    auto *view = menuBar()->addMenu(QStringLiteral("&View"));
    auto *tools = menuBar()->addMenu(QStringLiteral("&Tools"));
    auto *help = menuBar()->addMenu(QStringLiteral("&Help"));
    const auto add = [this](QMenu *menu, const QString &text, const QString &icon,
                            const QKeySequence &shortcut, std::function<void()> callback) {
        auto *action = menu->addAction(QIcon::fromTheme(icon), text);
        action->setShortcut(shortcut);
        connect(action, &QAction::triggered, this, [callback] { callback(); });
        return action;
    };
    auto *newAction = add(file, QStringLiteral("New Markdown"), QStringLiteral("document-new"), QKeySequence::New, [this] { newDocument(); });
    add(file, QStringLiteral("New code file…"), QStringLiteral("document-new"), QKeySequence(QStringLiteral("Ctrl+Shift+N")), [this] { chooseNewCodeFile(); });
    auto *openAction = add(file, QStringLiteral("Open files…"), QStringLiteral("document-open"), QKeySequence::Open, [this] { chooseFiles(); });
    auto *folderAction = add(file, QStringLiteral("Open project folder…"), QStringLiteral("folder-open"), QKeySequence(QStringLiteral("Ctrl+Shift+O")), [this] { chooseProject(); });
    recentMenu_ = file->addMenu(QStringLiteral("Recent files"));
    file->addSeparator();
    auto *saveAction = add(file, QStringLiteral("Save"), QStringLiteral("document-save"), QKeySequence::Save, [this] { if (auto *d = currentDocument()) saveDocument(d); });
    add(file, QStringLiteral("Save as…"), QStringLiteral("document-save-as"), QKeySequence::SaveAs, [this] { if (auto *d = currentDocument()) saveDocument(d, true); });
    add(file, QStringLiteral("Save all"), QStringLiteral("document-save-all"), QKeySequence(QStringLiteral("Ctrl+Alt+S")), [this] {
        for (int i = 0; i < tabs_->count(); ++i) {
            auto *document = qobject_cast<DocumentView *>(tabs_->widget(i));
            if (document->editor()->document()->isModified() && !saveDocument(document)) break;
        }
    });
    file->addSeparator();
    add(file, QStringLiteral("Export Markdown to HTML…"), QStringLiteral("document-export"), QKeySequence(QStringLiteral("Ctrl+Shift+E")), [this] { exportHtml(); });
    add(file, QStringLiteral("Print / Save as PDF…"), QStringLiteral("document-print"), QKeySequence::Print, [this] { printDocument(); });
    file->addSeparator();
    add(file, QStringLiteral("Close tab"), QStringLiteral("tab-close"), QKeySequence::Close, [this] { closeTab(tabs_->currentIndex()); });
    add(file, QStringLiteral("Quit"), QStringLiteral("application-exit"), QKeySequence::Quit, [this] { close(); });
    auto *undo = add(edit, QStringLiteral("Undo"), QStringLiteral("edit-undo"), QKeySequence::Undo, [this] { if (auto *d = currentDocument()) d->editor()->undo(); });
    auto *redo = add(edit, QStringLiteral("Redo"), QStringLiteral("edit-redo"), QKeySequence::Redo, [this] { if (auto *d = currentDocument()) d->editor()->redo(); });
    edit->addSeparator();
    add(edit, QStringLiteral("Cut"), QStringLiteral("edit-cut"), QKeySequence::Cut, [this] { if (auto *d = currentDocument()) d->editor()->cut(); });
    add(edit, QStringLiteral("Copy"), QStringLiteral("edit-copy"), QKeySequence::Copy, [this] { if (auto *d = currentDocument()) d->editor()->copy(); });
    add(edit, QStringLiteral("Paste"), QStringLiteral("edit-paste"), QKeySequence::Paste, [this] { if (auto *d = currentDocument()) d->editor()->paste(); });
    edit->addSeparator();
    add(edit, QStringLiteral("Find and replace…"), QStringLiteral("edit-find"), QKeySequence::Find, [this] { showFind(); });
    add(edit, QStringLiteral("Find next"), QStringLiteral("go-down"), QKeySequence::FindNext, [this] { findNext(); });
    add(edit, QStringLiteral("Find previous"), QStringLiteral("go-up"), QKeySequence::FindPrevious, [this] { findNext(true); });
    add(edit, QStringLiteral("Go to line…"), QStringLiteral("go-jump"), QKeySequence(QStringLiteral("Ctrl+L")), [this] {
        if (auto *d = currentDocument()) {
            bool ok = false;
            const int line = QInputDialog::getInt(this, QStringLiteral("Go to line"), QStringLiteral("Line number"),
                d->editor()->textCursor().blockNumber() + 1, 1, d->editor()->blockCount(), 1, &ok);
            if (ok) d->jumpToLine(line - 1);
        }
    });
    auto *bold = add(format, QStringLiteral("Bold"), QStringLiteral("format-text-bold"), QKeySequence(QStringLiteral("Ctrl+B")), [this] { if (auto *d = currentDocument()) d->editor()->wrapSelection(QStringLiteral("**"), QStringLiteral("**"), QStringLiteral("bold text")); });
    add(format, QStringLiteral("Italic"), QStringLiteral("format-text-italic"), QKeySequence(QStringLiteral("Ctrl+I")), [this] { if (auto *d = currentDocument()) d->editor()->wrapSelection(QStringLiteral("*"), QStringLiteral("*"), QStringLiteral("italic text")); });
    add(format, QStringLiteral("Inline code"), QStringLiteral("code-context"), QKeySequence(QStringLiteral("Ctrl+Shift+C")), [this] { if (auto *d = currentDocument()) d->editor()->wrapSelection(QStringLiteral("`"), QStringLiteral("`"), QStringLiteral("code")); });
    add(format, QStringLiteral("Link"), QStringLiteral("insert-link"), QKeySequence(QStringLiteral("Ctrl+K")), [this] { if (auto *d = currentDocument()) d->editor()->wrapSelection(QStringLiteral("["), QStringLiteral("](https://example.com)"), QStringLiteral("link text")); });
    add(format, QStringLiteral("Heading"), QStringLiteral("format-text-larger"), {}, [this] { if (auto *d = currentDocument()) d->editor()->prefixSelection(QStringLiteral("## ")); });
    add(format, QStringLiteral("Task list"), QStringLiteral("checkbox"), {}, [this] { if (auto *d = currentDocument()) d->editor()->prefixSelection(QStringLiteral("- [ ] ")); });
    view->addAction(projectDock_->toggleViewAction());
    view->addAction(outlineDock_->toggleViewAction());
    auto *themes = view->addMenu(QStringLiteral("Appearance"));
    auto *group = new QActionGroup(this);
    for (const QString &name : {QStringLiteral("Follow system"), QStringLiteral("Solarized Dark"), QStringLiteral("Dark"), QStringLiteral("Light")}) {
        auto *action = themes->addAction(name);
        action->setCheckable(true);
        action->setData(name);
        group->addAction(action);
        connect(action, &QAction::triggered, this, [this, name] { setAppearance(name); });
    }
    auto *wrap = view->addAction(QStringLiteral("Word wrap"));
    wrap->setCheckable(true);
    wrap->setChecked(true);
    connect(wrap, &QAction::toggled, this, [this](bool enabled) { if (auto *d = currentDocument()) d->editor()->setLineWrapMode(enabled ? QPlainTextEdit::WidgetWidth : QPlainTextEdit::NoWrap); });
    auto *terminalAction = add(tools, QStringLiteral("Toggle terminal"), QStringLiteral("utilities-terminal"), QKeySequence(QStringLiteral("Ctrl+`")), [this] { showTerminal(); });
    add(tools, QStringLiteral("End terminal session"), QStringLiteral("process-stop"), {}, [this] { closeTerminal(); });
    auto *aiAction = add(tools, QStringLiteral("Local AI assistant"), QStringLiteral("tools-wizard"), QKeySequence(QStringLiteral("Ctrl+Shift+A")), [this] { showAi(); });
    add(help, QStringLiteral("Welcome guide"), QStringLiteral("help-contents"), {}, [this] { showWelcome(); });
    add(help, QStringLiteral("About Markleaf"), QStringLiteral("help-about"), {}, [this] {
        QMessageBox::about(this, QStringLiteral("About Markleaf"), QStringLiteral("<h2>Markleaf 1.0</h2><p>A native C++ code and Markdown editor for Linux.</p><p>Qt 6 · KDE Syntax Highlighting · QTermWidget</p><p>Local autocomplete, on-demand terminal, optional local AI.<br>No background model or language server.</p>"));
    });
    auto *toolbar = addToolBar(QStringLiteral("Main"));
    newAction->setIconText(QStringLiteral("New"));
    openAction->setIconText(QStringLiteral("Open"));
    folderAction->setIconText(QStringLiteral("Project"));
    terminalAction->setIconText(QStringLiteral("Terminal"));
    aiAction->setIconText(QStringLiteral("AI"));
    toolbar->setObjectName(QStringLiteral("mainToolbar"));
    toolbar->setMovable(false);
    toolbar->setIconSize(QSize(20, 20));
    toolbar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    toolbar->addActions({newAction, openAction, folderAction, saveAction});
    toolbar->addSeparator();
    toolbar->addActions({undo, redo, bold});
    auto *spacer = new QWidget(toolbar);
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    toolbar->addWidget(spacer);
    toolbar->addActions({terminalAction, aiAction});
    toolbar->addSeparator();
    mode_ = new QComboBox(toolbar);
    mode_->setObjectName(QStringLiteral("viewMode"));
    mode_->addItems({QStringLiteral("Write"), QStringLiteral("Split"), QStringLiteral("Read")});
    mode_->setCurrentIndex(1);
    mode_->setToolTip(QStringLiteral("Markdown view"));
    toolbar->addWidget(mode_);
    connect(mode_, &QComboBox::currentIndexChanged, this, [this](int mode) { if (auto *d = currentDocument()) d->setMode(mode); });
}

void MainWindow::onCurrentChanged()
{
    for (int i = 0; i < tabs_->count(); ++i) qobject_cast<DocumentView *>(tabs_->widget(i))->setActive(i == tabs_->currentIndex());
    if (auto *document = currentDocument()) {
        const QSignalBlocker blocked(mode_);
        mode_->setEnabled(document->editor()->isMarkdown());
        mode_->setCurrentIndex(document->mode());
        setWindowTitle(document->displayName() + QStringLiteral(" — Markleaf"));
    }
    updateStatus();
    updateOutline();
}

void MainWindow::updateDocumentLabel(DocumentView *document)
{
    const int index = tabs_->indexOf(document);
    if (index < 0) return;
    const bool modified = document->editor()->document()->isModified();
    tabs_->setTabText(index, document->displayName() + (modified ? QStringLiteral(" •") : QString()));
    tabs_->setTabToolTip(index, document->file().path);
    if (document == currentDocument()) {
        setWindowTitle(document->displayName() + (modified ? QStringLiteral(" •") : QString()) + QStringLiteral(" — Markleaf"));
        statusTimer_.start();
    }
}

void MainWindow::updateStatus()
{
    auto *document = currentDocument();
    if (!document || !fileStatus_) return;
    const auto cursor = document->editor()->textCursor();
    position_->setText(QStringLiteral("Ln %1, Col %2   ·   %3 lines   ·   %4   ·   UTF-8%5   ·   %6   ")
        .arg(cursor.blockNumber() + 1).arg(cursor.positionInBlock() + 1).arg(document->editor()->blockCount())
        .arg(document->editor()->languageName(), document->file().utf8Bom ? QStringLiteral(" BOM") : QString(),
             document->file().crlf ? QStringLiteral("CRLF") : QStringLiteral("LF")));
    fileStatus_->setText(document->file().path.isEmpty() ? QStringLiteral("  Unsaved document") : QStringLiteral("  ") + document->file().path);
}
