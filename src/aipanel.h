#pragma once

#include <QWidget>
#include <QPointer>
#include <QJsonObject>
#include <QUrl>
#include <functional>

class QNetworkAccessManager;
class QNetworkReply;
class QComboBox;
class QLineEdit;
class QPlainTextEdit;
class QTextBrowser;
class QCheckBox;
class QPushButton;
class QLabel;

QJsonObject localAiRequest(bool ollama, const QString &model, const QString &prompt, const QString &context, bool gpu);
QString localAiToken(const QJsonObject &message, bool ollama);

class AiPanel final : public QWidget {
    Q_OBJECT
public:
    explicit AiPanel(bool persistSettings, QWidget *parent = nullptr, QNetworkAccessManager *networkOverride = nullptr);
    void setContextProvider(std::function<QString()> provider) { contextProvider_ = std::move(provider); }
private:
    void listModels();
    void sendPrompt();
    void consumeStream();
    void appendAnswer(const QString &text);
    void saveSettings();
    bool isOllama() const;
    QUrl endpoint(const QString &route) const;
    QNetworkAccessManager *network_;
    QPointer<QNetworkReply> reply_;
    QComboBox *provider_;
    QLineEdit *server_;
    QComboBox *model_;
    QComboBox *compute_;
    QPlainTextEdit *prompt_;
    QTextBrowser *answer_;
    QCheckBox *attach_;
    QPushButton *send_;
    QPushButton *stop_;
    QLabel *status_;
    std::function<QString()> contextProvider_;
    QByteArray pending_;
    QString answerText_;
    QString streamError_;
    bool persistSettings_;
    bool replyIsOllama_ = true;
};
