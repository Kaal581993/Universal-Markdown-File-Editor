#include "mainwindow.h"
#include "documentview.h"
#include "editor.h"

#include <QCheckBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QShortcut>
#include <QVBoxLayout>
#include <functional>

void MainWindow::buildFindBar(QVBoxLayout *layout)
{
    findBar_ = new QWidget(this);
    findBar_->setObjectName(QStringLiteral("findBar"));
    auto *row = new QHBoxLayout(findBar_);
    row->setContentsMargins(10, 8, 10, 8);
    find_ = new QLineEdit(findBar_);
    find_->setObjectName(QStringLiteral("findText"));
    find_->setPlaceholderText(QStringLiteral("Find text…"));
    find_->setClearButtonEnabled(true);
    replace_ = new QLineEdit(findBar_);
    replace_->setObjectName(QStringLiteral("replaceText"));
    replace_->setPlaceholderText(QStringLiteral("Replace with…"));
    caseSensitive_ = new QCheckBox(QStringLiteral("Match case"), findBar_);
    findStatus_ = new QLabel(findBar_);
    row->addWidget(find_, 2);
    const auto button = [this, row](const QString &label, const std::function<void()> &callback) {
        auto *b = new QPushButton(label, findBar_);
        row->addWidget(b);
        connect(b, &QPushButton::clicked, this, callback);
        return b;
    };
    button(QStringLiteral("Previous"), [this] { findNext(true); });
    button(QStringLiteral("Next"), [this] { findNext(); });
    row->addWidget(replace_, 2);
    button(QStringLiteral("Replace"), [this] { replaceOne(); });
    button(QStringLiteral("All"), [this] { replaceAll(); });
    row->addWidget(caseSensitive_);
    row->addWidget(findStatus_);
    button(QStringLiteral("×"), [this] {
        findBar_->hide();
        if (auto *document = currentDocument()) document->editor()->setFocus();
    })->setToolTip(QStringLiteral("Close find and replace (Esc)"));
    connect(find_, &QLineEdit::returnPressed, this, [this] { findNext(); });
    connect(replace_, &QLineEdit::returnPressed, this, &MainWindow::replaceOne);
    auto *escape = new QShortcut(QKeySequence(Qt::Key_Escape), findBar_);
    escape->setContext(Qt::WidgetWithChildrenShortcut);
    connect(escape, &QShortcut::activated, findBar_, &QWidget::hide);
    layout->addWidget(findBar_);
    findBar_->hide();
}

void MainWindow::showFind()
{
    if (auto *document = currentDocument()) {
        if (document->mode() == 2) document->setMode(1);
        const QString selected = document->editor()->textCursor().selectedText();
        if (!selected.isEmpty() && !selected.contains(QChar::ParagraphSeparator)) find_->setText(selected);
    }
    findBar_->show();
    find_->setFocus();
    find_->selectAll();
}

void MainWindow::findNext(bool previous)
{
    auto *document = currentDocument();
    if (!document || find_->text().isEmpty()) return;
    QTextDocument::FindFlags flags;
    if (caseSensitive_->isChecked()) flags |= QTextDocument::FindCaseSensitively;
    if (previous) flags |= QTextDocument::FindBackward;
    auto *editor = document->editor();
    QTextCursor found = editor->document()->find(find_->text(), editor->textCursor(), flags);
    bool wrapped = false;
    if (found.isNull()) {
        found = editor->document()->find(find_->text(), previous ? editor->document()->characterCount() - 1 : 0, flags);
        wrapped = true;
    }
    if (found.isNull()) findStatus_->setText(QStringLiteral("No matches"));
    else {
        editor->setTextCursor(found);
        editor->ensureCursorVisible();
        findStatus_->setText(wrapped ? QStringLiteral("Wrapped") : QStringLiteral("Match"));
    }
}

void MainWindow::replaceOne()
{
    auto *document = currentDocument();
    if (!document || find_->text().isEmpty()) return;
    auto cursor = document->editor()->textCursor();
    const auto sensitivity = caseSensitive_->isChecked() ? Qt::CaseSensitive : Qt::CaseInsensitive;
    if (cursor.hasSelection() && cursor.selectedText().compare(find_->text(), sensitivity) == 0)
        cursor.insertText(replace_->text());
    findNext();
}

void MainWindow::replaceAll()
{
    auto *document = currentDocument();
    if (!document || find_->text().isEmpty()) return;
    QTextDocument::FindFlags flags;
    if (caseSensitive_->isChecked()) flags |= QTextDocument::FindCaseSensitively;
    QTextCursor group(document->editor()->document());
    group.beginEditBlock();
    int count = 0;
    int position = 0;
    while (true) {
        QTextCursor match = document->editor()->document()->find(find_->text(), position, flags);
        if (match.isNull()) break;
        match.insertText(replace_->text());
        position = match.position();
        ++count;
    }
    group.endEditBlock();
    findStatus_->setText(QStringLiteral("%1 replaced").arg(count));
}
