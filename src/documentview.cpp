#include "documentview.h"
#include "editor.h"

#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QLabel>
#include <QRegularExpression>
#include <QScrollBar>
#include <QSet>
#include <QSplitter>
#include <QTextBlock>
#include <QTextBrowser>
#include <QUrl>
#include <QVBoxLayout>

QList<Heading> markdownHeadings(const QString &text)
{
    QList<Heading> result;
    const auto lines = text.split(QChar('\n'));
    static const QRegularExpression fence(QStringLiteral(R"(^ {0,3}(`{3,}|~{3,})(.*)$)"));
    static const QRegularExpression heading(QStringLiteral(R"(^ {0,3}(#{1,6})(?:[ \t]+(.*)|$))"));
    static const QRegularExpression closing(QStringLiteral(R"(\s+#+\s*$)"));
    static const QRegularExpression setext(QStringLiteral(R"(^ {0,3}(=+|-+)\s*$)"));
    QChar fenceCharacter;
    int fenceLength = 0;
    for (int index = 0; index < lines.size() && result.size() < 1000; ++index) {
        const auto f = fence.match(lines.at(index));
        if (f.hasMatch()) {
            if (fenceLength == 0) {
                fenceCharacter = f.captured(1).at(0);
                fenceLength = f.captured(1).size();
            } else if (f.captured(1).at(0) == fenceCharacter && f.captured(1).size() >= fenceLength
                       && f.captured(2).trimmed().isEmpty()) fenceLength = 0;
            continue;
        }
        if (fenceLength) continue;
        const auto h = heading.match(lines.at(index));
        if (h.hasMatch()) {
            QString label = h.captured(2).trimmed();
            label.remove(closing);
            result.append({label, int(h.captured(1).size()), index});
        } else if (index + 1 < lines.size() && !lines.at(index).trimmed().isEmpty()) {
            const auto s = setext.match(lines.at(index + 1));
            if (s.hasMatch()) {
                result.append({lines.at(index).trimmed(), s.captured(1).startsWith(QChar('=')) ? 1 : 2, index});
                ++index;
            }
        }
    }
    return result;
}

DocumentView::DocumentView(KSyntaxHighlighting::Repository *repository, QWidget *parent)
    : QWidget(parent), editor_(new MarkdownEditor(repository, this)), preview_(new QTextBrowser(this)),
      sourcePanel_(new QWidget(this)), previewPanel_(new QWidget(this)), splitter_(new QSplitter(this))
{
    setObjectName(QStringLiteral("documentView"));
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    const auto addPanel = [](QWidget *panel, QWidget *content, const QString &title) {
        auto *box = new QVBoxLayout(panel);
        box->setContentsMargins(0, 0, 0, 0);
        box->setSpacing(0);
        auto *label = new QLabel(title, panel);
        label->setObjectName(QStringLiteral("paneLabel"));
        label->setContentsMargins(18, 10, 12, 10);
        box->addWidget(label);
        box->addWidget(content, 1);
    };
    addPanel(sourcePanel_, editor_, QStringLiteral("SOURCE"));
    addPanel(previewPanel_, preview_, QStringLiteral("MARKDOWN PREVIEW"));
    splitter_->setChildrenCollapsible(false);
    splitter_->setHandleWidth(2);
    splitter_->addWidget(sourcePanel_);
    splitter_->addWidget(previewPanel_);
    splitter_->setSizes({600, 600});
    layout->addWidget(splitter_);
    preview_->setObjectName(QStringLiteral("markdownPreview"));
    preview_->setAccessibleName(QStringLiteral("Rendered Markdown preview"));
    preview_->setFrameShape(QFrame::NoFrame);
    preview_->setOpenLinks(false);
    preview_->setOpenExternalLinks(false);
    preview_->document()->setDocumentMargin(28);
    QFont readingFont = font();
    readingFont.setPointSize(12);
    preview_->setFont(readingFont);
    previewTimer_.setSingleShot(true);
    previewTimer_.setInterval(220);
    connect(&previewTimer_, &QTimer::timeout, this, &DocumentView::refreshPreview);
    connect(editor_, &QPlainTextEdit::textChanged, this, [this] {
        if (active_ && mode_ != 0 && editor_->isMarkdown()) previewTimer_.start();
        emit contentChanged();
    });
    connect(preview_, &QTextBrowser::anchorClicked, this, [this](const QUrl &link) {
        if (link.isRelative() && link.path().isEmpty() && link.hasFragment()) {
            preview_->scrollToAnchor(link.fragment());
            return;
        }
        const QUrl resolved = preview_->document()->baseUrl().resolved(link);
        if (resolved.isLocalFile()) {
            const QString path = resolved.toLocalFile();
            if (QFileInfo(path).isFile()) emit openFileRequested(path);
        } else if (resolved.scheme() == QStringLiteral("https") || resolved.scheme() == QStringLiteral("http")
                   || resolved.scheme() == QStringLiteral("mailto")) QDesktopServices::openUrl(resolved);
    });
}

QString DocumentView::displayName() const
{
    return file_.path.isEmpty() ? untitledName_ : QFileInfo(file_.path).fileName();
}

void DocumentView::setUntitledName(const QString &name)
{
    untitledName_ = name;
    editor_->setLanguageForFile(name);
    setMode(mode_);
}

void DocumentView::load(const MarkdownFile &file)
{
    file_ = file;
    editor_->setLanguageForFile(file.path.isEmpty() ? untitledName_ : file.path);
    editor_->setPlainText(file.text);
    editor_->document()->setModified(false);
    setMode(editor_->isMarkdown() ? 1 : 0);
}

void DocumentView::setMode(int mode)
{
    mode_ = editor_->isMarkdown() ? qBound(0, mode, 2) : 0;
    sourcePanel_->setVisible(mode_ != 2);
    previewPanel_->setVisible(mode_ != 0);
    if (mode_ != 0 && active_) refreshPreview();
    else previewTimer_.stop();
}

void DocumentView::setActive(bool active)
{
    active_ = active;
    if (active_ && mode_ != 0) refreshPreview();
    else previewTimer_.stop();
}

void DocumentView::setAppearance(const QString &theme, bool dark)
{
    editor_->setEditorTheme(theme, dark);
    const QString accent = theme == QStringLiteral("Solarized Dark") ? QStringLiteral("#2aa198")
                                                                     : (dark ? QStringLiteral("#62d5b4") : QStringLiteral("#168368"));
    const QString background = dark ? QStringLiteral("#073642") : QStringLiteral("#edf4f1");
    preview_->document()->setDefaultStyleSheet(QStringLiteral(
        "body { line-height: 1.6; } h1 { font-size: 26pt; font-weight: 700; margin-bottom: 18px; }"
        "h2 { font-size: 19pt; margin-top: 24px; } h3 { font-size: 15pt; margin-top: 18px; }"
        "p { margin-top: 10px; margin-bottom: 12px; } a { color: %1; }"
        "code, pre { font-family: monospace; background-color: %2; }"
        "blockquote { color: %1; margin-left: 16px; }"
        "td, th { padding: 8px 12px; } th { background-color: %2; }").arg(accent, background));
    if (active_ && mode_ != 0) refreshPreview();
}

void DocumentView::refreshPreview()
{
    if (!editor_->isMarkdown()) return;
    if (editor_->document()->characterCount() > 512 * 1024) {
        preview_->setPlainText(QStringLiteral("Live preview is paused for documents above 512 KiB to keep editing responsive.\n\nYou can continue editing and saving the complete file."));
        return;
    }
    const int scroll = preview_->verticalScrollBar()->value();
    const QString base = file_.path.isEmpty() ? QDir::homePath() : QFileInfo(file_.path).absolutePath();
    preview_->document()->setBaseUrl(QUrl::fromLocalFile(base + QChar('/')));
    preview_->document()->setMarkdown(editor_->toPlainText(), QTextDocument::MarkdownDialectGitHub);
    QSet<QString> usedAnchors;
    for (QTextBlock block = preview_->document()->begin(); block.isValid(); block = block.next()) {
        if (!block.blockFormat().headingLevel()) continue;
        QString anchor = block.text().toLower();
        anchor.remove(QRegularExpression(QStringLiteral(R"([^\p{L}\p{N}\s_\-])")));
        anchor.replace(QRegularExpression(QStringLiteral(R"(\s)")), QStringLiteral("-"));
        const QString root = anchor;
        int suffix = 1;
        while (usedAnchors.contains(anchor)) anchor = root + QChar('-') + QString::number(suffix++);
        usedAnchors.insert(anchor);
        QTextCursor cursor(block);
        cursor.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
        QTextCharFormat format;
        format.setAnchor(true);
        format.setAnchorNames({anchor});
        cursor.mergeCharFormat(format);
    }
    preview_->verticalScrollBar()->setValue(scroll);
}

void DocumentView::jumpToLine(int line)
{
    const QTextBlock source = editor_->document()->findBlockByNumber(line);
    if (!source.isValid()) return;
    editor_->setTextCursor(QTextCursor(source));
    editor_->centerCursor();
    if (mode_ != 2) editor_->setFocus();
    if (mode_ == 0) return;
    const auto headings = markdownHeadings(editor_->toPlainText());
    int target = 0;
    while (target < headings.size() && headings.at(target).line != line) ++target;
    int index = 0;
    for (QTextBlock block = preview_->document()->begin(); block.isValid(); block = block.next()) {
        if (block.blockFormat().headingLevel() && index++ == target) {
            preview_->setTextCursor(QTextCursor(block));
            preview_->ensureCursorVisible();
            break;
        }
    }
}

void DocumentView::markSaved()
{
    editor_->document()->setModified(false);
    editor_->setLanguageForFile(file_.path);
    setMode(editor_->isMarkdown() ? mode_ : 0);
}
