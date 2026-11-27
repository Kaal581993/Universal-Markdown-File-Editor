#include "editor.h"

#include <KSyntaxHighlighting/SyntaxHighlighter>
#include <KSyntaxHighlighting/Theme>
#include <QFontDatabase>
#include <QAbstractItemView>
#include <QCompleter>
#include <QSet>
#include <QStringListModel>
#include <QKeyEvent>
#include <QPainter>
#include <QRegularExpression>
#include <QScrollBar>
#include <QTextBlock>

class LineNumberArea final : public QWidget {
public:
    explicit LineNumberArea(MarkdownEditor *editor) : QWidget(editor), editor_(editor) {}
    QSize sizeHint() const override { return {editor_->lineNumberWidth(), 0}; }
protected:
    void paintEvent(QPaintEvent *event) override { editor_->paintLineNumbers(event); }
private:
    MarkdownEditor *editor_;
};

MarkdownEditor::MarkdownEditor(KSyntaxHighlighting::Repository *repository, QWidget *parent)
    : QPlainTextEdit(parent), numbers_(new LineNumberArea(this)), repository_(repository),
      highlighter_(new KSyntaxHighlighting::SyntaxHighlighter(document())),
      completer_(new QCompleter(this)), completionModel_(new QStringListModel(this))
{
    setObjectName(QStringLiteral("markdownEditor"));
    setAccessibleName(QStringLiteral("Code and Markdown source editor"));
    QFont codeFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    codeFont.setPointSize(12);
    setFont(codeFont);
    setTabStopDistance(fontMetrics().horizontalAdvance(QChar(' ')) * 4);
    setLineWrapMode(QPlainTextEdit::WidgetWidth);
    setFrameShape(QFrame::NoFrame);
    document()->setDocumentMargin(18);
    setPlaceholderText(QStringLiteral("# Your next idea\n\nStart writing in Markdown…"));
    completer_->setWidget(this);
    completer_->setModel(completionModel_);
    completer_->setCaseSensitivity(Qt::CaseInsensitive);
    completer_->setCompletionMode(QCompleter::PopupCompletion);
    completer_->setMaxVisibleItems(9);
    connect(completer_, qOverload<const QString &>(&QCompleter::activated), this, &MarkdownEditor::insertCompletion);
    vocabularyTimer_.setSingleShot(true);
    vocabularyTimer_.setInterval(800);
    connect(&vocabularyTimer_, &QTimer::timeout, this, &MarkdownEditor::refreshVocabulary);
    connect(this, &QPlainTextEdit::textChanged, this, [this] { vocabularyTimer_.start(); });
    setLanguageForFile(QStringLiteral("Untitled.md"));
    connect(this, &QPlainTextEdit::blockCountChanged, this, &MarkdownEditor::updateMargin);
    connect(this, &QPlainTextEdit::cursorPositionChanged, this, &MarkdownEditor::updateCurrentLine);
    connect(this, &QPlainTextEdit::updateRequest, this, [this](const QRect &rect, int dy) {
        if (dy) numbers_->scroll(0, dy);
        else numbers_->update(0, rect.y(), numbers_->width(), rect.height());
        if (rect.contains(viewport()->rect())) updateMargin();
    });
    updateMargin();
    setDark(true);
}

void MarkdownEditor::setDark(bool dark)
{
    setEditorTheme(QString(), dark);
}

void MarkdownEditor::setEditorTheme(const QString &themeName, bool dark)
{
    using Theme = KSyntaxHighlighting::Theme;
    auto theme = repository_->theme(themeName);
    if (!theme.isValid()) theme = repository_->defaultTheme(dark ? KSyntaxHighlighting::Repository::DarkTheme
                                                               : KSyntaxHighlighting::Repository::LightTheme);
    highlighter_->setTheme(theme);
    QPalette p = palette();
    p.setColor(QPalette::Base, QColor(theme.editorColor(Theme::BackgroundColor)));
    p.setColor(QPalette::Text, QColor(theme.textColor(Theme::Normal)));
    p.setColor(QPalette::Highlight, QColor(theme.editorColor(Theme::TextSelection)));
    setPalette(p);
    gutterColor_ = QColor(theme.editorColor(Theme::IconBorder));
    numberColor_ = QColor(theme.editorColor(Theme::LineNumbers));
    currentLineColor_ = QColor(theme.editorColor(Theme::CurrentLine));
    if (themeName == QStringLiteral("Solarized Dark")) {
        p.setColor(QPalette::Base, QColor(QStringLiteral("#002b36")));
        setPalette(p);
        gutterColor_ = QColor(QStringLiteral("#073642"));
        currentLineColor_ = QColor(QStringLiteral("#073642"));
    }
    updateCurrentLine();
    numbers_->update();
}

void MarkdownEditor::setLanguageForFile(const QString &path)
{
    auto definition = repository_->definitionForFileName(path);
    if (!definition.isValid() && (path.endsWith(QStringLiteral(".md"), Qt::CaseInsensitive)
                                || path.endsWith(QStringLiteral(".markdown"), Qt::CaseInsensitive)))
        definition = repository_->definitionForName(QStringLiteral("Markdown"));
    language_ = definition.isValid() ? definition.name() : QStringLiteral("Plain Text");
    highlighter_->setDefinition(definition);
    languageWords_.clear();
    for (const QString &list : definition.keywordLists()) {
        for (const QString &word : definition.keywordList(list)) {
            if (word.size() >= 2 && word.size() <= 64 && !word.contains(QChar(' '))) languageWords_.append(word);
            if (languageWords_.size() >= 5000) break;
        }
        if (languageWords_.size() >= 5000) break;
    }
    snippets_.clear();
    if (language_.contains(QStringLiteral("JavaScript")) || language_.contains(QStringLiteral("TypeScript"))
        || path.endsWith(QStringLiteral(".tsx")) || path.endsWith(QStringLiteral(".jsx"))) {
        languageWords_ += QStringLiteral("useState useEffect useMemo useCallback useRef useContext createRoot Fragment defineComponent computed onMounted reactive createApp ref Component Injectable inject signal computed NgModule describe it expect fetch Promise console").split(QChar(' '));
        snippets_.insert(QStringLiteral("useEffect"), QStringLiteral("useEffect(() => {\n    \n}, []);"));
    }
    if (language_ == QStringLiteral("Java")) {
        languageWords_ += QStringLiteral("Controller Get Post Put Delete Body QueryValue PathVariable Singleton Inject Client Introspected Validated Micronaut HttpResponse HttpRequest Optional CompletableFuture").split(QChar(' '));
        snippets_.insert(QStringLiteral("controller"), QStringLiteral("@Controller(\"/api\")\npublic class Controller {\n    @Get\n    public String index() {\n        return \"Hello\";\n    }\n}"));
    }
    if (language_.contains(QStringLiteral("C++"))) {
        languageWords_ += QStringLiteral("QString QVector QList QMap QObject QWidget connect signals slots Q_OBJECT std unique_ptr shared_ptr make_unique make_shared vector string optional constexpr nullptr").split(QChar(' '));
        snippets_.insert(QStringLiteral("main"), QStringLiteral("int main() {\n    \n    return 0;\n}"));
    }
    if (language_ == QStringLiteral("Rust")) {
        languageWords_ += QStringLiteral("println format vec String Vec Option Result Some None Ok Err tokio serde derive async await").split(QChar(' '));
        snippets_.insert(QStringLiteral("main"), QStringLiteral("fn main() {\n    \n}"));
    }
    if (isMarkdown()) languageWords_ += QStringLiteral("https http markdown cpp java rust javascript typescript json bash").split(QChar(' '));
    refreshVocabulary();
}

void MarkdownEditor::refreshVocabulary()
{
    QSet<QString> words(languageWords_.begin(), languageWords_.end());
    QTextCursor sample(document());
    sample.setPosition(qMin(131072, document()->characterCount() - 1), QTextCursor::KeepAnchor);
    static const QRegularExpression token(QStringLiteral(R"([\p{L}_$][\p{L}\p{N}_$]{2,63})"));
    auto matches = token.globalMatch(sample.selectedText());
    while (matches.hasNext() && words.size() < 7000) words.insert(matches.next().captured());
    for (auto it = snippets_.cbegin(); it != snippets_.cend(); ++it) words.insert(it.key());
    QStringList sorted = words.values();
    sorted.sort(Qt::CaseInsensitive);
    completionModel_->setStringList(sorted);
}

QStringList MarkdownEditor::completionWords() const
{
    return completionModel_->stringList();
}

QString MarkdownEditor::wordPrefix() const
{
    const QTextCursor cursor = textCursor();
    const QString before = cursor.block().text().left(cursor.positionInBlock());
    int start = before.size();
    while (start > 0 && (before.at(start - 1).isLetterOrNumber() || before.at(start - 1) == QChar('_')
                        || before.at(start - 1) == QChar('$'))) --start;
    return before.mid(start);
}

void MarkdownEditor::showCompletions()
{
    const QString prefix = wordPrefix();
    completer_->setCompletionPrefix(prefix);
    if (completer_->completionCount() == 0) { completer_->popup()->hide(); return; }
    completer_->popup()->setCurrentIndex(completer_->completionModel()->index(0, 0));
    QRect rect = cursorRect();
    rect.setWidth(qMax(240, completer_->popup()->sizeHintForColumn(0) + 28));
    completer_->complete(rect);
}

void MarkdownEditor::insertCompletion(const QString &word)
{
    QTextCursor cursor = textCursor();
    cursor.movePosition(QTextCursor::Left, QTextCursor::KeepAnchor, wordPrefix().size());
    cursor.insertText(snippets_.value(word, word));
    setTextCursor(cursor);
}

int MarkdownEditor::lineNumberWidth() const
{
    return 22 + fontMetrics().horizontalAdvance(QChar('9')) * QString::number(qMax(1, blockCount())).size();
}

void MarkdownEditor::updateMargin()
{
    setViewportMargins(lineNumberWidth(), 0, 0, 0);
}

void MarkdownEditor::resizeEvent(QResizeEvent *event)
{
    QPlainTextEdit::resizeEvent(event);
    const QRect cr = contentsRect();
    numbers_->setGeometry(cr.left(), cr.top(), lineNumberWidth(), cr.height());
}

void MarkdownEditor::paintLineNumbers(QPaintEvent *event)
{
    QPainter painter(numbers_);
    painter.fillRect(event->rect(), gutterColor_);
    QTextBlock block = firstVisibleBlock();
    int top = qRound(blockBoundingGeometry(block).translated(contentOffset()).top());
    while (block.isValid() && top <= event->rect().bottom()) {
        const int height = qRound(blockBoundingRect(block).height());
        if (block.isVisible() && top + height >= event->rect().top()) {
            painter.setPen(block == textCursor().block() ? palette().color(QPalette::Text) : numberColor_);
            painter.drawText(0, top, numbers_->width() - 10, fontMetrics().height(),
                             Qt::AlignRight, QString::number(block.blockNumber() + 1));
        }
        top += height;
        block = block.next();
    }
}

void MarkdownEditor::updateCurrentLine()
{
    QTextEdit::ExtraSelection selection;
    selection.format.setBackground(currentLineColor_);
    selection.format.setProperty(QTextFormat::FullWidthSelection, true);
    selection.cursor = textCursor();
    selection.cursor.clearSelection();
    setExtraSelections({selection});
    numbers_->update();
}

void MarkdownEditor::wrapSelection(const QString &before, const QString &after, const QString &placeholder)
{
    QTextCursor cursor = textCursor();
    const int start = cursor.selectionStart();
    QString selected = cursor.selectedText();
    selected.replace(QChar::ParagraphSeparator, QChar('\n'));
    if (selected.isEmpty()) selected = placeholder;
    cursor.beginEditBlock();
    cursor.insertText(before + selected + after);
    cursor.setPosition(start + before.size());
    cursor.setPosition(start + before.size() + selected.size(), QTextCursor::KeepAnchor);
    cursor.endEditBlock();
    setTextCursor(cursor);
    setFocus();
}

void MarkdownEditor::prefixSelection(const QString &prefix)
{
    QTextCursor cursor = textCursor();
    const int first = document()->findBlock(cursor.selectionStart()).blockNumber();
    int end = cursor.selectionEnd();
    if (cursor.hasSelection() && document()->findBlock(end).position() == end) --end;
    const int last = document()->findBlock(end).blockNumber();
    cursor.beginEditBlock();
    for (int line = last; line >= first; --line) {
        cursor.setPosition(document()->findBlockByNumber(line).position());
        cursor.insertText(prefix);
    }
    cursor.endEditBlock();
    setTextCursor(cursor);
    setFocus();
}

void MarkdownEditor::indentSelection(bool remove)
{
    QTextCursor cursor = textCursor();
    if (!remove && !cursor.hasSelection()) {
        cursor.insertText(QStringLiteral("    "));
        return;
    }
    const int first = document()->findBlock(cursor.selectionStart()).blockNumber();
    int end = cursor.selectionEnd();
    if (cursor.hasSelection() && document()->findBlock(end).position() == end) --end;
    const int last = document()->findBlock(end).blockNumber();
    cursor.beginEditBlock();
    for (int line = last; line >= first; --line) {
        const QTextBlock block = document()->findBlockByNumber(line);
        cursor.setPosition(block.position());
        if (!remove) cursor.insertText(QStringLiteral("    "));
        else {
            int count = 0;
            while (count < qMin(4, int(block.text().size())) && block.text().at(count) == QChar(' ')) ++count;
            if (block.text().startsWith(QChar('\t'))) count = 1;
            cursor.setPosition(block.position() + count, QTextCursor::KeepAnchor);
            cursor.removeSelectedText();
        }
    }
    cursor.endEditBlock();
    setTextCursor(cursor);
}

void MarkdownEditor::keyPressEvent(QKeyEvent *event)
{
    if (completer_->popup()->isVisible()) {
        switch (event->key()) {
        case Qt::Key_Enter: case Qt::Key_Return: case Qt::Key_Escape: case Qt::Key_Tab: case Qt::Key_Backtab:
            event->ignore();
            return;
        default: break;
        }
    }
    if (event->key() == Qt::Key_Space && event->modifiers().testFlag(Qt::ControlModifier)) {
        showCompletions();
        return;
    }
    if (event->key() == Qt::Key_Tab && event->modifiers() == Qt::NoModifier) {
        indentSelection(false);
        return;
    }
    if (event->key() == Qt::Key_Backtab) {
        indentSelection(true);
        return;
    }
    if ((event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
        && event->modifiers() == Qt::NoModifier && !textCursor().hasSelection()) {
        QTextCursor cursor = textCursor();
        const QString line = cursor.block().text().left(cursor.positionInBlock());
        static const QRegularExpression list(QStringLiteral(R"(^(\s*)([-+*]|\d+\.)(\s+)(\[[ xX]\]\s+)?(.*)$)"));
        const auto match = isMarkdown() ? list.match(line) : QRegularExpressionMatch();
        if (match.hasMatch()) {
            cursor.beginEditBlock();
            if (match.captured(5).trimmed().isEmpty()) {
                cursor.movePosition(QTextCursor::StartOfBlock, QTextCursor::KeepAnchor);
                cursor.removeSelectedText();
            } else {
                QString marker = match.captured(2);
                if (marker.endsWith(QChar('.'))) {
                    bool ok = false;
                    const qlonglong number = marker.chopped(1).toLongLong(&ok);
                    if (ok && number < 999999999) marker = QString::number(number + 1) + QChar('.');
                }
                cursor.insertText(QChar('\n') + match.captured(1) + marker + QChar(' ')
                                  + (match.captured(4).isEmpty() ? QString() : QStringLiteral("[ ] ")));
            }
            cursor.endEditBlock();
            setTextCursor(cursor);
            return;
        }
        static const QRegularExpression indent(QStringLiteral(R"(^[ \t]+)"));
        const auto whitespace = indent.match(line);
        if (whitespace.hasMatch()) {
            cursor.insertText(QChar('\n') + whitespace.captured());
            setTextCursor(cursor);
            return;
        }
    }
    QPlainTextEdit::keyPressEvent(event);
    if (!isMarkdown() && !event->text().isEmpty() && wordPrefix().size() >= 2
        && !(event->modifiers() & (Qt::ControlModifier | Qt::AltModifier))) showCompletions();
    else completer_->popup()->hide();
}
