#include "mainwindow.h"
#include "documentview.h"
#include "editor.h"

#include <QCloseEvent>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QPrintDialog>
#include <QPrinter>
#include <QSaveFile>
#include <QSettings>
#include <QStatusBar>
#include <QTabWidget>
#include <QTextBrowser>

bool MainWindow::confirmClose(DocumentView *document)
{
    if (!document->editor()->document()->isModified()) return true;
    tabs_->setCurrentWidget(document);
    const auto answer = QMessageBox::warning(this, QStringLiteral("Unsaved changes"),
        QStringLiteral("Save changes to %1?").arg(document->displayName()),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    if (answer == QMessageBox::Discard) return true;
    return answer == QMessageBox::Save && saveDocument(document);
}

void MainWindow::closeTab(int index)
{
    auto *document = qobject_cast<DocumentView *>(tabs_->widget(index));
    if (!document || !confirmClose(document)) return;
    tabs_->removeTab(index);
    delete document;
    if (tabs_->count() == 0) newDocument();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    for (int index = 0; index < tabs_->count(); ++index) {
        if (!confirmClose(qobject_cast<DocumentView *>(tabs_->widget(index)))) {
            event->ignore();
            return;
        }
    }
    if (persistSettings_) {
        QSettings settings;
        settings.setValue(QStringLiteral("geometry"), saveGeometry());
        settings.setValue(QStringLiteral("appearance"), appearance_);
        settings.setValue(QStringLiteral("lastDirectory"), lastDirectory_);
        settings.setValue(QStringLiteral("recentFiles"), recentFiles_);
    }
    event->accept();
}

void MainWindow::updateRecentMenu()
{
    recentMenu_->clear();
    for (const QString &path : recentFiles_) {
        auto *action = recentMenu_->addAction(path);
        connect(action, &QAction::triggered, this, [this, path] { openFile(path); });
    }
    recentMenu_->setEnabled(!recentFiles_.isEmpty());
}

void MainWindow::exportHtml()
{
    auto *document = currentDocument();
    if (!document || !document->editor()->isMarkdown()) {
        statusBar()->showMessage(QStringLiteral("Open a Markdown document to export HTML."), 4000);
        return;
    }
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Export HTML"),
        lastDirectory_ + QChar('/') + QFileInfo(document->displayName()).completeBaseName() + QStringLiteral(".html"),
        QStringLiteral("HTML files (*.html)"));
    if (path.isEmpty()) return;
    QTextDocument rendered;
    rendered.setMarkdown(document->editor()->toPlainText(), QTextDocument::MarkdownDialectGitHub);
    rendered.setMetaInformation(QTextDocument::DocumentTitle, document->displayName());
    const QByteArray html = rendered.toHtml().toUtf8();
    QSaveFile output(path);
    if (!output.open(QIODevice::WriteOnly) || output.write(html) != html.size() || !output.commit())
        QMessageBox::warning(this, QStringLiteral("Export failed"), output.errorString());
    else statusBar()->showMessage(QStringLiteral("Exported %1").arg(path), 4000);
}

void MainWindow::printDocument()
{
    auto *document = currentDocument();
    if (!document) return;
    QPrinter printer(QPrinter::HighResolution);
    printer.setDocName(document->displayName());
    QPrintDialog dialog(&printer, this);
    if (dialog.exec() != QDialog::Accepted) return;
    if (document->editor()->isMarkdown()) {
        QTextDocument rendered;
        rendered.setBaseUrl(document->preview()->document()->baseUrl());
        rendered.setMarkdown(document->editor()->toPlainText(), QTextDocument::MarkdownDialectGitHub);
        rendered.print(&printer);
    } else document->editor()->document()->print(&printer);
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasUrls()) event->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent *event)
{
    for (const QUrl &url : event->mimeData()->urls()) {
        if (!url.isLocalFile()) continue;
        if (QFileInfo(url.toLocalFile()).isDir()) openProject(url.toLocalFile());
        else openFile(url.toLocalFile());
    }
    event->acceptProposedAction();
}
