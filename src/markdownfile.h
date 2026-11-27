#pragma once

#include <QByteArray>
#include <QString>

struct MarkdownFile {
    QString path;
    QString text;
    QByteArray fingerprint;
    bool utf8Bom = false;
    bool crlf = false;
};

enum class SaveResult { Saved, Conflict, Failed };

bool readMarkdown(const QString &path, MarkdownFile &result, QString &error);
SaveResult writeMarkdown(const QString &path, MarkdownFile &file, const QString &text,
                         QString &error, bool overwriteExternal = false);
