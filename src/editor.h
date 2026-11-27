#pragma once

#include <QPlainTextEdit>
#include <QMap>
#include <QTimer>
#include <KSyntaxHighlighting/Repository>

namespace KSyntaxHighlighting { class SyntaxHighlighter; }
class LineNumberArea;
class QCompleter;
class QStringListModel;

class MarkdownEditor final : public QPlainTextEdit {
    Q_OBJECT
public:
    explicit MarkdownEditor(KSyntaxHighlighting::Repository *repository, QWidget *parent = nullptr);
    void setDark(bool dark);
    void setEditorTheme(const QString &themeName, bool dark);
    void setLanguageForFile(const QString &path);
    QString languageName() const { return language_; }
    bool isMarkdown() const { return language_ == QStringLiteral("Markdown"); }
    QStringList completionWords() const;
    void showCompletions();
    void wrapSelection(const QString &before, const QString &after, const QString &placeholder);
    void prefixSelection(const QString &prefix);
    int lineNumberWidth() const;
    void paintLineNumbers(QPaintEvent *event);

protected:
    void resizeEvent(QResizeEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    void updateMargin();
    void updateCurrentLine();
    void indentSelection(bool remove);
    void refreshVocabulary();
    QString wordPrefix() const;
    void insertCompletion(const QString &word);
    LineNumberArea *numbers_;
    KSyntaxHighlighting::Repository *repository_;
    KSyntaxHighlighting::SyntaxHighlighter *highlighter_;
    QColor gutterColor_;
    QColor numberColor_;
    QColor currentLineColor_;
    QCompleter *completer_;
    QStringListModel *completionModel_;
    QTimer vocabularyTimer_;
    QStringList languageWords_;
    QMap<QString, QString> snippets_;
    QString language_ = QStringLiteral("Markdown");
};
