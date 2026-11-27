#pragma once
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTimer>
#include <cstring>
#include <utility>

// In-memory transport exercises the real client without a model or network socket.
class FixtureReply final : public QNetworkReply {
public:
    FixtureReply(const QNetworkRequest &request, QList<QByteArray> chunks, QObject *parent)
        : QNetworkReply(parent), chunks_(std::move(chunks))
    {
        setRequest(request);
        setUrl(request.url());
        setAttribute(QNetworkRequest::HttpStatusCodeAttribute, 200);
        open(QIODevice::ReadOnly | QIODevice::Unbuffered);
        QTimer::singleShot(1, this, [this] { deliver(); });
    }
    void abort() override
    {
        if (isFinished()) return;
        setError(QNetworkReply::OperationCanceledError, QStringLiteral("Cancelled"));
        setFinished(true);
        emit errorOccurred(error());
        emit finished();
    }
    qint64 bytesAvailable() const override { return available_.size() + QNetworkReply::bytesAvailable(); }
protected:
    qint64 readData(char *data, qint64 maximum) override
    {
        if (available_.isEmpty()) return isFinished() ? -1 : 0;
        const qint64 count = qMin(maximum, qint64(available_.size()));
        std::memcpy(data, available_.constData(), count);
        available_.remove(0, count);
        return count;
    }
private:
    void deliver()
    {
        if (isFinished()) return;
        if (chunks_.isEmpty()) { setFinished(true); emit finished(); return; }
        available_ += chunks_.takeFirst();
        emit readyRead();
        if (!isFinished()) QTimer::singleShot(2, this, [this] { deliver(); });
    }
    QList<QByteArray> chunks_;
    QByteArray available_;
};

class FixtureNetwork final : public QNetworkAccessManager {
public:
    QList<QByteArray> nextChunks;
    QByteArray lastBody;
    QUrl lastUrl;
    int requests = 0;
protected:
    QNetworkReply *createRequest(Operation, const QNetworkRequest &request, QIODevice *outgoing) override
    {
        ++requests;
        lastUrl = request.url();
        lastBody = outgoing ? outgoing->readAll() : QByteArray();
        return new FixtureReply(request, std::exchange(nextChunks, {}), this);
    }
};
