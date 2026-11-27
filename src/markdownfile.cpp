#include "markdownfile.h"

#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStringDecoder>

namespace {
constexpr qint64 MaximumFileSize = 24 * 1024 * 1024;

QString resolvedPath(const QString &path)
{
    const QFileInfo info(path);
    return info.exists() ? info.canonicalFilePath() : info.absoluteFilePath();
}

QByteArray digest(const QByteArray &data)
{
    return QCryptographicHash::hash(data, QCryptographicHash::Sha256);
}
}

bool readMarkdown(const QString &path, MarkdownFile &result, QString &error)
{
    QFile input(path);
    if (!input.open(QIODevice::ReadOnly)) {
        error = input.errorString();
        return false;
    }
    if (input.size() > MaximumFileSize) {
        error = QStringLiteral("This file is larger than the 24 MiB editor limit.");
        return false;
    }
    const QByteArray raw = input.read(MaximumFileSize + 1);
    if (raw.size() > MaximumFileSize) {
        error = QStringLiteral("This file is larger than the 24 MiB editor limit.");
        return false;
    }
    if (input.error() != QFileDevice::NoError) {
        error = input.errorString();
        return false;
    }
    if (raw.contains('\0')) {
        error = QStringLiteral("This appears to be a binary or UTF-16 file. Open a UTF-8 Markdown file instead.");
        return false;
    }
    MarkdownFile loaded;
    loaded.path = resolvedPath(path);
    loaded.fingerprint = digest(raw);
    loaded.utf8Bom = raw.startsWith("\xEF\xBB\xBF");
    loaded.crlf = raw.contains("\r\n");
    QStringDecoder decoder(QStringDecoder::Utf8, QStringConverter::Flag::Stateless);
    loaded.text = decoder(loaded.utf8Bom ? raw.mid(3) : raw);
    if (decoder.hasError()) {
        error = QStringLiteral("This file is not valid UTF-8. Convert it to UTF-8 before editing.");
        return false;
    }
    loaded.text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    loaded.text.replace(QChar('\r'), QChar('\n'));
    result = std::move(loaded);
    error.clear();
    return true;
}

SaveResult writeMarkdown(const QString &path, MarkdownFile &file, const QString &text,
                         QString &error, bool overwriteExternal)
{
    const QString target = resolvedPath(path);
    if (!overwriteExternal && target == file.path && !file.fingerprint.isEmpty()) {
        QFile current(target);
        if (!current.open(QIODevice::ReadOnly) || current.size() > MaximumFileSize
            || digest(current.read(MaximumFileSize + 1)) != file.fingerprint) {
            error = QStringLiteral("The file on disk has changed or was removed since you opened it.");
            return SaveResult::Conflict;
        }
    }
    QString outputText = text;
    if (file.crlf) outputText.replace(QStringLiteral("\n"), QStringLiteral("\r\n"));
    QByteArray bytes = outputText.toUtf8();
    if (file.utf8Bom) bytes.prepend("\xEF\xBB\xBF");
    QSaveFile output(target);
    if (!output.open(QIODevice::WriteOnly)) {
        error = output.errorString();
        return SaveResult::Failed;
    }
    if (output.write(bytes) != bytes.size() || !output.commit()) {
        error = output.errorString();
        return SaveResult::Failed;
    }
    file.path = target;
    file.text = text;
    file.fingerprint = digest(bytes);
    error.clear();
    return SaveResult::Saved;
}
