#include "aipanel.h"

#include <QCheckBox>
#include <QClipboard>
#include <QApplication>
#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QTextBrowser>
#include <QVBoxLayout>

AiPanel::AiPanel(bool persistSettings, QWidget *parent, QNetworkAccessManager *networkOverride)
    : QWidget(parent), network_(networkOverride ? networkOverride : new QNetworkAccessManager(this)), persistSettings_(persistSettings)
{
    setObjectName(QStringLiteral("aiPanel"));
    auto *layout = new QVBoxLayout(this);
    auto *intro = new QLabel(QStringLiteral("Connect a local Ollama or llama.cpp server.\nAI runs only when you press Ask. Models are not bundled."), this);
    intro->setWordWrap(true);
    layout->addWidget(intro);
    auto *form = new QFormLayout;
    provider_ = new QComboBox(this);
    provider_->setObjectName(QStringLiteral("aiProvider"));
    provider_->addItems({QStringLiteral("Ollama"), QStringLiteral("llama.cpp / compatible")});
    server_ = new QLineEdit(QStringLiteral("http://127.0.0.1:11434"), this);
    server_->setObjectName(QStringLiteral("aiServer"));
    model_ = new QComboBox(this);
    model_->setEditable(true);
    model_->setObjectName(QStringLiteral("aiModel"));
    model_->lineEdit()->setPlaceholderText(QStringLiteral("Choose a local model"));
    compute_ = new QComboBox(this);
    compute_->addItems({QStringLiteral("CPU · 2 threads"), QStringLiteral("Allow GPU offload")});
    compute_->setToolTip(QStringLiteral("Ollama: CPU uses 2 threads and no GPU. llama.cpp: compute is configured on the server."));
    form->addRow(QStringLiteral("Provider"), provider_);
    form->addRow(QStringLiteral("Local server"), server_);
    form->addRow(QStringLiteral("Model"), model_);
    form->addRow(QStringLiteral("Compute"), compute_);
    layout->addLayout(form);
    auto *list = new QPushButton(QStringLiteral("List installed models"), this);
    list->setObjectName(QStringLiteral("listAiModels"));
    layout->addWidget(list);
    attach_ = new QCheckBox(QStringLiteral("Attach selection / current file (up to 8k characters)"), this);
    attach_->setChecked(false);
    layout->addWidget(attach_);
    prompt_ = new QPlainTextEdit(this);
    prompt_->setObjectName(QStringLiteral("aiPrompt"));
    prompt_->setPlaceholderText(QStringLiteral("Explain, suggest code, or review a selection…"));
    prompt_->setMaximumHeight(125);
    prompt_->document()->setMaximumBlockCount(100);
    layout->addWidget(prompt_);
    auto *row = new QHBoxLayout;
    send_ = new QPushButton(QStringLiteral("Ask"), this);
    send_->setObjectName(QStringLiteral("askAi"));
    stop_ = new QPushButton(QStringLiteral("Stop"), this);
    stop_->setObjectName(QStringLiteral("stopAi"));
    stop_->setEnabled(false);
    auto *copy = new QPushButton(QStringLiteral("Copy answer"), this);
    row->addWidget(send_);
    row->addWidget(stop_);
    row->addWidget(copy);
    layout->addLayout(row);
    status_ = new QLabel(QStringLiteral("Idle · no model started by Markleaf"), this);
    status_->setObjectName(QStringLiteral("aiStatus"));
    status_->setWordWrap(true);
    layout->addWidget(status_);
    answer_ = new QTextBrowser(this);
    answer_->setOpenLinks(false);
    answer_->setObjectName(QStringLiteral("aiAnswer"));
    layout->addWidget(answer_, 1);
    auto *limits = new QLabel(QStringLiteral("Ollama: 2k-token context, 512-token reply; unload after reply.\nFor a small model, try Qwen2.5-Coder 0.5B (about 398 MB to download)."), this);
    limits->setWordWrap(true);
    layout->addWidget(limits);
    if (persistSettings_) {
        QSettings settings;
        provider_->setCurrentIndex(settings.value(QStringLiteral("ai/provider"), 0).toInt());
        server_->setText(settings.value(QStringLiteral("ai/server"), server_->text()).toString());
        model_->setEditText(settings.value(QStringLiteral("ai/model")).toString());
    }
    connect(list, &QPushButton::clicked, this, &AiPanel::listModels);
    connect(send_, &QPushButton::clicked, this, &AiPanel::sendPrompt);
    connect(stop_, &QPushButton::clicked, this, [this] { if (reply_) reply_->abort(); });
    connect(copy, &QPushButton::clicked, this, [this] { qApp->clipboard()->setText(answerText_); });
    connect(provider_, &QComboBox::currentIndexChanged, this, [this](int index) {
        server_->setText(index == 0 ? QStringLiteral("http://127.0.0.1:11434") : QStringLiteral("http://127.0.0.1:8080/v1"));
        model_->clear();
        compute_->setEnabled(index == 0);
    });
    compute_->setEnabled(isOllama());
}

bool AiPanel::isOllama() const
{
    return provider_->currentIndex() == 0;
}

QUrl AiPanel::endpoint(const QString &route) const
{
    QUrl url(server_->text().trimmed());
    const QString host = url.host().toLower();
    if (!url.isValid() || (url.scheme() != QStringLiteral("http") && url.scheme() != QStringLiteral("https"))
        || (host != QStringLiteral("127.0.0.1") && host != QStringLiteral("localhost") && host != QStringLiteral("::1")))
        return {};
    QString path = url.path();
    while (path.endsWith(QChar('/'))) path.chop(1);
    url.setPath(path + route);
    url.setQuery(QString());
    url.setFragment(QString());
    url.setUserInfo(QString());
    return url;
}

void AiPanel::saveSettings()
{
    if (!persistSettings_) return;
    QSettings settings;
    settings.setValue(QStringLiteral("ai/provider"), provider_->currentIndex());
    settings.setValue(QStringLiteral("ai/server"), server_->text());
    settings.setValue(QStringLiteral("ai/model"), model_->currentText());
}
