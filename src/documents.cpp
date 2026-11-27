#include "mainwindow.h"
#include "documentview.h"
#include "editor.h"

#include <QComboBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QStatusBar>
#include <QTabWidget>

DocumentView *MainWindow::newDocument(const QString &name)
{
    auto *document = new DocumentView(&repository_, tabs_);
    document->setActive(false);
    document->setUntitledName(name.isEmpty() ? QStringLiteral("Untitled-%1.md").arg(++untitledCounter_) : name);
    document->setAppearance(appearance_ == QStringLiteral("Solarized Dark") ? appearance_ : QString(), dark_);
    tabs_->addTab(document, document->displayName());
    connect(document, &DocumentView::contentChanged, this, [this, document] { updateDocumentLabel(document); });
    connect(document->editor()->document(), &QTextDocument::modificationChanged, this, [this, document] { updateDocumentLabel(document); });
    connect(document->editor(), &QPlainTextEdit::cursorPositionChanged, this, [this] { updateStatus(); });
    connect(document, &DocumentView::openFileRequested, this, &MainWindow::openFile);
    tabs_->setCurrentWidget(document);
    document->editor()->setFocus();
    return document;
}

void MainWindow::chooseNewCodeFile()
{
    bool ok = false;
    const QString name = QInputDialog::getText(this, QStringLiteral("New code file"),
        QStringLiteral("File name (the extension selects the language)"), QLineEdit::Normal, QStringLiteral("main.cpp"), &ok);
    if (ok && !name.trimmed().isEmpty()) newDocument(QFileInfo(name.trimmed()).fileName());
}

bool MainWindow::openFile(const QString &path)
{
    const QString canonical = QFileInfo(path).canonicalFilePath();
    for (int index = 0; index < tabs_->count(); ++index) {
        auto *document = qobject_cast<DocumentView *>(tabs_->widget(index));
        if (!canonical.isEmpty() && document->file().path == canonical) {
            tabs_->setCurrentIndex(index);
            return true;
        }
    }
    MarkdownFile file;
    QString error;
    if (!readMarkdown(path, file, error)) {
        QMessageBox::warning(this, QStringLiteral("Could not open file"), path + QStringLiteral("\n\n") + error);
        return false;
    }
    auto *document = newDocument(QFileInfo(path).fileName());
    document->load(file);
    // Keep the source only once; the QTextDocument owns the working copy.
    document->file().text.clear();
    document->file().text.squeeze();
    updateDocumentLabel(document);
    lastDirectory_ = QFileInfo(path).absolutePath();
    recentFiles_.removeAll(file.path);
    recentFiles_.prepend(file.path);
    recentFiles_ = recentFiles_.mid(0, 10);
    updateRecentMenu();
    onCurrentChanged();
    return true;
}

void MainWindow::chooseFiles()
{
    const QStringList paths = QFileDialog::getOpenFileNames(this, QStringLiteral("Open files"), lastDirectory_,
        QStringLiteral("Code and Markdown (*.md *.markdown *.txt *.c *.h *.cpp *.hpp *.cc *.java *.js *.jsx *.ts *.tsx *.rs *.go *.html *.css *.scss *.json *.yaml *.yml *.toml *.xml *.sql *.sh *.cmake);;All files (*)"));
    for (const QString &path : paths) openFile(path);
}

bool MainWindow::saveDocument(DocumentView *document, bool saveAs)
{
    if (!document) return false;
    QString path = document->file().path;
    if (saveAs || path.isEmpty()) {
        path = QFileDialog::getSaveFileName(this, QStringLiteral("Save file"),
            path.isEmpty() ? lastDirectory_ + QChar('/') + document->displayName() : path, QStringLiteral("All files (*)"));
        if (path.isEmpty()) return false;
    }
    const QString canonical = QFileInfo(path).canonicalFilePath();
    for (int index = 0; index < tabs_->count(); ++index) {
        auto *other = qobject_cast<DocumentView *>(tabs_->widget(index));
        if (other != document && !canonical.isEmpty() && other->file().path == canonical) {
            QMessageBox::warning(this, QStringLiteral("File already open"), QStringLiteral("That file is open in another tab. Save under a different name."));
            return false;
        }
    }
    QString error;
    const QString text = document->editor()->toPlainText();
    SaveResult result = writeMarkdown(path, document->file(), text, error);
    if (result == SaveResult::Conflict) {
        QMessageBox conflict(QMessageBox::Warning, QStringLiteral("File changed on disk"),
            error + QStringLiteral("\n\nOverwrite the disk version with your changes?"),
            QMessageBox::Save | QMessageBox::Cancel, this);
        conflict.button(QMessageBox::Save)->setText(QStringLiteral("Overwrite"));
        conflict.setDefaultButton(QMessageBox::Cancel);
        if (conflict.exec() != QMessageBox::Save) return false;
        result = writeMarkdown(path, document->file(), text, error, true);
    }
    if (result != SaveResult::Saved) {
        QMessageBox::warning(this, QStringLiteral("Could not save file"), error);
        return false;
    }
    document->file().text.clear();
    document->file().text.squeeze();
    document->markSaved();
    document->setAppearance(appearance_ == QStringLiteral("Solarized Dark") ? appearance_ : QString(), dark_);
    lastDirectory_ = QFileInfo(path).absolutePath();
    updateDocumentLabel(document);
    onCurrentChanged();
    statusBar()->showMessage(QStringLiteral("Saved %1").arg(document->displayName()), 3000);
    return true;
}

void MainWindow::showWelcome()
{
    auto *document = newDocument(QStringLiteral("Welcome.md"));
    QFile welcome(QStringLiteral(":/assets/Welcome.md"));
    if (welcome.open(QIODevice::ReadOnly)) {
        MarkdownFile file;
        file.text = QString::fromUtf8(welcome.readAll());
        document->load(file);
        document->file().text.clear();
    }
    updateDocumentLabel(document);
    onCurrentChanged();
}
