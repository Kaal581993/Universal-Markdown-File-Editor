#include "mainwindow.h"
#include "documentview.h"
#include "editor.h"

#include <QCheckBox>
#include <QDesktopServices>
#include <QDir>
#include <QDockWidget>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QHeaderView>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QSortFilterProxyModel>
#include <QTreeView>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace {
class ProjectFilter final : public QSortFilterProxyModel {
protected:
    bool filterAcceptsRow(int row, const QModelIndex &parent) const override
    {
        const auto *model = qobject_cast<QFileSystemModel *>(sourceModel());
        const QModelIndex index = model->index(row, 0, parent);
        const QString root = property("projectRoot").toString();
        const QString path = model->filePath(index);
        if (!root.isEmpty() && (path == root || root.startsWith(path + QChar('/')))) return true;
        static const QSet<QString> generated{QStringLiteral(".git"), QStringLiteral("node_modules"),
            QStringLiteral(".cache"), QStringLiteral("build"), QStringLiteral("dist"), QStringLiteral("target"), QStringLiteral(".gradle")};
        return property("showGenerated").toBool() || !model->isDir(index) || !generated.contains(model->fileName(index));
    }
};
}

void MainWindow::buildPanels()
{
    projectDock_ = new QDockWidget(QStringLiteral("Project"), this);
    projectDock_->setObjectName(QStringLiteral("projectDock"));
    auto *panel = new QWidget(projectDock_);
    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(8, 4, 8, 8);
    auto *open = new QPushButton(QStringLiteral("Open project folder…"), panel);
    auto *create = new QPushButton(QStringLiteral("New file…"), panel);
    auto *generated = new QCheckBox(QStringLiteral("Show generated folders"), panel);
    generated->setObjectName(QStringLiteral("showGeneratedFolders"));
    projectTree_ = new QTreeView(panel);
    projectTree_->setObjectName(QStringLiteral("projectExplorer"));
    projectTree_->setHeaderHidden(true);
    projectTree_->setUniformRowHeights(true);
    projectTree_->setAnimated(false);
    projectTree_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    layout->addWidget(open);
    layout->addWidget(create);
    layout->addWidget(projectTree_, 1);
    layout->addWidget(generated);
    projectDock_->setWidget(panel);
    addDockWidget(Qt::LeftDockWidgetArea, projectDock_);
    connect(open, &QPushButton::clicked, this, &MainWindow::chooseProject);
    connect(create, &QPushButton::clicked, this, &MainWindow::createProjectFile);
    connect(generated, &QCheckBox::toggled, this, [this](bool checked) {
        if (fileProxy_) { fileProxy_->setProperty("showGenerated", checked); fileProxy_->invalidate(); }
    });
    connect(projectTree_, &QTreeView::doubleClicked, this, [this](const QModelIndex &index) {
        if (!fileModel_ || !fileProxy_) return;
        const QModelIndex source = fileProxy_->mapToSource(index);
        if (!fileModel_->isDir(source)) openFile(fileModel_->filePath(source));
    });
    outlineDock_ = new QDockWidget(QStringLiteral("Contents / Symbols"), this);
    outlineDock_->setObjectName(QStringLiteral("outlineDock"));
    outline_ = new QTreeWidget(outlineDock_);
    outline_->setHeaderHidden(true);
    outline_->setRootIsDecorated(false);
    outline_->setUniformRowHeights(true);
    outlineDock_->setWidget(outline_);
    addDockWidget(Qt::LeftDockWidgetArea, outlineDock_);
    splitDockWidget(projectDock_, outlineDock_, Qt::Vertical);
    resizeDocks({projectDock_}, {230}, Qt::Horizontal);
    resizeDocks({projectDock_, outlineDock_}, {420, 220}, Qt::Vertical);
    connect(outline_, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem *item) {
        if (auto *document = currentDocument()) document->jumpToLine(item->data(0, Qt::UserRole).toInt());
    });
    terminalDock_ = new QDockWidget(QStringLiteral("Terminal"), this);
    terminalDock_->setObjectName(QStringLiteral("terminalDock"));
    addDockWidget(Qt::BottomDockWidgetArea, terminalDock_);
    terminalDock_->hide();
    aiDock_ = new QDockWidget(QStringLiteral("Local AI"), this);
    aiDock_->setObjectName(QStringLiteral("aiDock"));
    addDockWidget(Qt::RightDockWidgetArea, aiDock_);
    aiDock_->hide();
}

void MainWindow::chooseProject()
{
    const QString path = QFileDialog::getExistingDirectory(this, QStringLiteral("Open project"), lastDirectory_);
    if (!path.isEmpty()) openProject(path);
}

void MainWindow::openProject(const QString &path)
{
    if (!QFileInfo(path).isDir()) return;
    projectPath_ = QFileInfo(path).canonicalFilePath();
    lastDirectory_ = projectPath_;
    if (!fileModel_) {
        fileModel_ = new QFileSystemModel(this);
        fileModel_->setOption(QFileSystemModel::DontUseCustomDirectoryIcons, true);
        fileModel_->setFilter(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden);
        fileProxy_ = new ProjectFilter;
        fileProxy_->setParent(this);
        fileProxy_->setSourceModel(fileModel_);
        projectTree_->setModel(fileProxy_);
        for (int column = 1; column < 4; ++column) projectTree_->hideColumn(column);
    }
    fileProxy_->setProperty("projectRoot", projectPath_);
    fileProxy_->setProperty("showGenerated", findChild<QCheckBox *>(QStringLiteral("showGeneratedFolders"))->isChecked());
    fileProxy_->invalidate();
    projectTree_->setRootIndex(fileProxy_->mapFromSource(fileModel_->setRootPath(projectPath_)));
    projectDock_->setWindowTitle(QStringLiteral("Project · ") + QFileInfo(projectPath_).fileName());
    projectDock_->show();
}

void MainWindow::createProjectFile()
{
    if (projectPath_.isEmpty()) { chooseProject(); if (projectPath_.isEmpty()) return; }
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Create file"), projectPath_ + QStringLiteral("/untitled.md"));
    if (path.isEmpty()) return;
    if (QFileInfo::exists(path)) { openFile(path); return; }
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
        QMessageBox::warning(this, QStringLiteral("Could not create file"), file.errorString());
        return;
    }
    file.close();
    openFile(path);
}

void MainWindow::revealCurrentFile()
{
    if (auto *document = currentDocument(); document && !document->file().path.isEmpty())
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(document->file().path).absolutePath()));
}

void MainWindow::updateOutline()
{
    outline_->clear();
    auto *document = currentDocument();
    if (!document || document->editor()->document()->characterCount() > 512 * 1024) return;
    const QString text = document->editor()->toPlainText();
    QList<Heading> entries;
    if (document->editor()->isMarkdown()) entries = markdownHeadings(text);
    else {
        static const QRegularExpression symbol(QStringLiteral(R"(^\s*(?:(?:export|public|private|protected|static|async|final|abstract)\s+)*(?:(?:class|struct|enum|interface|fn|function|trait|impl|record)\s+([\w:]+)|(?:[\w:*&<>]+\s+)+([\w~]+)\s*\([^;]*\)\s*(?:const\s*)?\{))"));
        const auto lines = text.split(QChar('\n'));
        for (int line = 0; line < lines.size() && entries.size() < 300; ++line) {
            const auto match = symbol.match(lines.at(line));
            if (match.hasMatch()) entries.append({match.captured(1).isEmpty() ? match.captured(2) : match.captured(1), 1, line});
        }
    }
    for (const auto &entry : entries) {
        auto *item = new QTreeWidgetItem(outline_, {QString(qMax(0, entry.level - 1) * 2, QChar(' ')) + entry.text});
        item->setData(0, Qt::UserRole, entry.line);
        item->setToolTip(0, QStringLiteral("Line %1").arg(entry.line + 1));
    }
}
