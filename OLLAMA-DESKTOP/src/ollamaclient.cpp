#include "ollamaclient.h"

#include <QNetworkRequest>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QUrl>

OllamaClient::OllamaClient(QObject *parent)
    : QObject(parent)
    , m_nam(new QNetworkAccessManager(this))
{
}

void OllamaClient::setBaseUrl(const QString &url)
{
    m_baseUrl = url;
    if (m_baseUrl.endsWith(QLatin1Char('/')))
        m_baseUrl.chop(1);
}

QString OllamaClient::baseUrl() const
{
    return m_baseUrl;
}

bool OllamaClient::isBusy() const
{
    return m_busy;
}

void OllamaClient::listModels()
{
    QNetworkRequest req(QUrl(m_baseUrl + QStringLiteral("/api/tags")));
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    QNetworkReply *reply = m_nam->get(req);
    connect(reply, &QNetworkReply::finished, this, &OllamaClient::onModelsFinished);
}

void OllamaClient::onModelsFinished()
{
    QNetworkReply *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;

    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError) {
        emit connectionStatus(false);
        emit modelsFailed(reply->errorString());
        return;
    }

    const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
    if (!doc.isObject()) {
        emit connectionStatus(false);
        emit modelsFailed(QStringLiteral("Invalid response from Ollama"));
        return;
    }

    QStringList models;
    const QJsonArray arr = doc.object().value(QStringLiteral("models")).toArray();
    for (const QJsonValue &v : arr) {
        const QString name = v.toObject().value(QStringLiteral("name")).toString();
        if (!name.isEmpty())
            models << name;
    }

    emit connectionStatus(true);
    emit modelsReady(models);
}

void OllamaClient::chat(const QString &model, const QJsonArray &messages, bool stream)
{
    if (m_busy)
        stop();

    m_busy = true;
    m_streamBuffer.clear();

    QJsonObject payload;
    payload.insert(QStringLiteral("model"), model);
    payload.insert(QStringLiteral("messages"), messages);
    payload.insert(QStringLiteral("stream"), stream);

    QJsonObject options;
    options.insert(QStringLiteral("temperature"), 0.4);
    payload.insert(QStringLiteral("options"), options);

    QNetworkRequest req(QUrl(m_baseUrl + QStringLiteral("/api/chat")));
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);

    m_currentReply = m_nam->post(req, QJsonDocument(payload).toJson(QJsonDocument::Compact));
    connect(m_currentReply, &QNetworkReply::readyRead, this, &OllamaClient::onChatReadyRead);
    connect(m_currentReply, &QNetworkReply::finished, this, &OllamaClient::onChatFinished);
}

void OllamaClient::stop()
{
    if (m_currentReply) {
        m_currentReply->abort();
        m_currentReply->deleteLater();
        m_currentReply = nullptr;
    }
    m_busy = false;
}

void OllamaClient::onChatReadyRead()
{
    if (!m_currentReply)
        return;

    m_streamBuffer.append(m_currentReply->readAll());

    // Ollama streams NDJSON (one JSON object per line)
    int nl;
    while ((nl = m_streamBuffer.indexOf('\n')) >= 0) {
        QByteArray line = m_streamBuffer.left(nl).trimmed();
        m_streamBuffer.remove(0, nl + 1);

        if (line.isEmpty())
            continue;

        const QJsonDocument doc = QJsonDocument::fromJson(line);
        if (!doc.isObject())
            continue;

        const QJsonObject obj = doc.object();
        if (obj.value(QStringLiteral("done")).toBool()) {
            // final chunk may still contain content
            const QString content = obj.value(QStringLiteral("message"))
                                        .toObject()
                                        .value(QStringLiteral("content"))
                                        .toString();
            if (!content.isEmpty())
                emit streamChunk(content);
            continue;
        }

        const QString content = obj.value(QStringLiteral("message"))
                                    .toObject()
                                    .value(QStringLiteral("content"))
                                    .toString();
        if (!content.isEmpty())
            emit streamChunk(content);
    }
}

void OllamaClient::onChatFinished()
{
    if (!m_currentReply)
        return;

    QNetworkReply *reply = m_currentReply;
    m_currentReply = nullptr;
    m_busy = false;

    if (reply->error() == QNetworkReply::OperationCanceledError) {
        reply->deleteLater();
        emit streamFinished();
        return;
    }

    if (reply->error() != QNetworkReply::NoError) {
        const QString err = reply->errorString();
        reply->deleteLater();
        emit streamError(err);
        return;
    }

    // drain any remaining buffer
    m_streamBuffer.append(reply->readAll());
    reply->deleteLater();

    int nl;
    while ((nl = m_streamBuffer.indexOf('\n')) >= 0) {
        QByteArray line = m_streamBuffer.left(nl).trimmed();
        m_streamBuffer.remove(0, nl + 1);
        if (line.isEmpty())
            continue;
        const QJsonDocument doc = QJsonDocument::fromJson(line);
        if (!doc.isObject())
            continue;
        const QString content = doc.object()
                                    .value(QStringLiteral("message"))
                                    .toObject()
                                    .value(QStringLiteral("content"))
                                    .toString();
        if (!content.isEmpty())
            emit streamChunk(content);
    }

    emit streamFinished();
}
