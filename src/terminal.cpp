#include "mainwindow.h"
#include "aipanel.h"
#include "documentview.h"
#include "editor.h"

#include <QDir>
#include <QDockWidget>
#include <QFileInfo>
#include <QFontDatabase>
#include <QMessageBox>
#include <QTextBlock>
#include <qtermwidget.h>

void MainWindow::showTerminal()
{
    if (terminal_ && terminalDock_->isVisible()) { terminalDock_->hide(); return; }
    if (!terminal_) {
        terminal_ = new QTermWidget(0, terminalDock_);
        terminal_->setObjectName(QStringLiteral("embeddedTerminal"));
        terminal_->setHistorySize(1000);
        terminal_->setBlinkingCursor(false);
        terminal_->setTerminalFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        terminal_->setTerminalOpacity(1.0);
        terminal_->setColorScheme(appearance_ == QStringLiteral("Solarized Dark") ? QStringLiteral("Solarized")
                                    : dark_ ? QStringLiteral("BreezeModified") : QStringLiteral("SolarizedLight"));
        const QString shell = qEnvironmentVariable("SHELL", QStringLiteral("/bin/bash"));
        terminal_->setShellProgram(QFileInfo(shell).isExecutable() ? shell : QStringLiteral("/bin/bash"));
        terminal_->setWorkingDirectory(projectPath_.isEmpty() ? lastDirectory_ : projectPath_);
        terminal_->setScrollBarPosition(QTermWidget::ScrollBarRight);
        terminal_->setFlowControlEnabled(false);
        terminalDock_->setWidget(terminal_);
        connect(terminal_, &QTermWidget::finished, this, [this] {
            terminalDock_->hide();
            if (terminal_) terminal_->deleteLater();
            terminal_ = nullptr;
        });
        terminal_->startShellProgram();
    }
    terminalDock_->show();
    resizeDocks({terminalDock_}, {240}, Qt::Vertical);
    terminal_->setFocus();
}

void MainWindow::closeTerminal()
{
    if (!terminal_) return;
    if (QMessageBox::question(this, QStringLiteral("End terminal session"),
        QStringLiteral("Close this shell and any running terminal jobs?"), QMessageBox::Yes | QMessageBox::Cancel,
        QMessageBox::Cancel) != QMessageBox::Yes) return;
    terminalDock_->hide();
    auto *terminal = terminal_;
    terminal_ = nullptr;
    terminal->disconnect(this);
    delete terminal;
}

void MainWindow::showAi()
{
    if (aiDock_->isVisible()) { aiDock_->hide(); return; }
    if (!aiPanel_) {
        aiPanel_ = new AiPanel(persistSettings_, aiDock_);
        aiPanel_->setContextProvider([this] {
            auto *document = currentDocument();
            if (!document) return QString();
            QTextCursor cursor = document->editor()->textCursor();
            if (!cursor.hasSelection()) {
                cursor.setPosition(0);
                cursor.setPosition(qMin(8000, document->editor()->document()->characterCount() - 1), QTextCursor::KeepAnchor);
            } else if (cursor.selectionEnd() - cursor.selectionStart() > 8000) {
                const int start = cursor.selectionStart();
                cursor.setPosition(start);
                cursor.setPosition(start + 8000, QTextCursor::KeepAnchor);
            }
            QString code = cursor.selectedText();
            code.replace(QChar::ParagraphSeparator, QChar('\n'));
            return QStringLiteral("File: %1 (%2)\n%3").arg(document->displayName(), document->editor()->languageName(), code);
        });
        aiDock_->setWidget(aiPanel_);
    }
    aiDock_->show();
    resizeDocks({aiDock_}, {360}, Qt::Horizontal);
}
