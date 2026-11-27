#pragma once

#include "markdownfile.h"
#include <QWidget>
#include <QTimer>

namespace KSyntaxHighlighting { class Repository; }
class MarkdownEditor;
class QTextBrowser;
class QSplitter;

struct Heading {
    QString text;
    int level;
    int line;
};
QList<Heading> markdownHeadings(const QString &text);

class DocumentView final : public QWidget {
    Q_OBJECT
public:
    explicit DocumentView(KSyntaxHighlighting::Repository *repository, QWidget *parent = nullptr);
    MarkdownEditor *editor() const { return editor_; }
    QTextBrowser *preview() const { return preview_; }
    MarkdownFile &file() { return file_; }
    const MarkdownFile &file() const { return file_; }
    QString displayName() const;
    void load(const MarkdownFile &file);
    void setUntitledName(const QString &name);
    void setMode(int mode);
    int mode() const { return mode_; }
    void setActive(bool active);
    void setAppearance(const QString &theme, bool dark);
    void refreshPreview();
    void jumpToLine(int line);
    void markSaved();
signals:
    void contentChanged();
    void openFileRequested(const QString &path);
private:
    MarkdownFile file_;
    MarkdownEditor *editor_;
    QTextBrowser *preview_;
    QWidget *sourcePanel_;
    QWidget *previewPanel_;
    QSplitter *splitter_;
    QTimer previewTimer_;
    QString untitledName_ = QStringLiteral("Untitled.md");
    int mode_ = 1;
    bool active_ = true;
};
