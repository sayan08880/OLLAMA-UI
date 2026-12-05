#include "ollamaclient.h"

#include <QNetworkRequest>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QUrl>
#include <QTimer>

OllamaClient::OllamaClient(QObject *parent)
    : QObject(parent)
    , m_nam(new QNetworkAccessManager(this))
{
    m_chatTimeout = new QTimer(this);
    m_chatTimeout->setSingleShot(true);
    connect(m_chatTimeout, &QTimer::timeout, this, &OllamaClient::onChatTimeout);
}

void OllamaClient::setBaseUrl(const QString &url)
{
    m_baseUrl = url.trimmed();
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

void OllamaClient::setRequestTimeoutMs(int ms)
{
    m_requestTimeoutMs = qMax(0, ms);
}

int OllamaClient::requestTimeoutMs() const
{
    return m_requestTimeoutMs;
}

void OllamaClient::listModels()
{
    // Abort any in-flight model list so only the newest response wins
    if (m_modelsReply) {
        m_modelsReply->disconnect(this);
        m_modelsReply->abort();
        m_modelsReply->deleteLater();
        m_modelsReply = nullptr;
    }

    QNetworkRequest req(QUrl(m_baseUrl + QStringLiteral("/api/tags")));
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    if (m_requestTimeoutMs > 0)
        req.setTransferTimeout(m_requestTimeoutMs);

    m_modelsReply = m_nam->get(req);
    connect(m_modelsReply, &QNetworkReply::finished, this, &OllamaClient::onModelsFinished);
}

void OllamaClient::onModelsFinished()
{
    QNetworkReply *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;

    // Ignore stale model-list replies
    if (reply != m_modelsReply) {
        reply->deleteLater();
        return;
    }
    m_modelsReply = nullptr;
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError) {
        emit connectionStatus(false);
        const QString body = extractErrorBody(reply);
        emit modelsFailed(body.isEmpty() ? reply->errorString() : body);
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
    if (model.trimmed().isEmpty()) {
        emit streamError(QStringLiteral("Model name is empty"));
        return;
    }
    if (messages.isEmpty()) {
        emit streamError(QStringLiteral("Message list is empty"));
        return;
    }

    if (m_busy)
        stop();

    m_busy = true;
    m_userCancelled = false;
    m_receivedDone = false;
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
    if (m_requestTimeoutMs > 0)
        req.setTransferTimeout(m_requestTimeoutMs);

    QNetworkReply *reply = m_nam->post(req, QJsonDocument(payload).toJson(QJsonDocument::Compact));
    m_currentReply = reply;

    connect(reply, &QNetworkReply::readyRead, this, &OllamaClient::onChatReadyRead);
    connect(reply, &QNetworkReply::finished, this, &OllamaClient::onChatFinished);

    if (m_requestTimeoutMs > 0)
        m_chatTimeout->start(m_requestTimeoutMs);
}

void OllamaClient::stop()
{
    m_userCancelled = true;
    m_chatTimeout->stop();

    if (m_currentReply) {
        QNetworkReply *reply = m_currentReply;
        m_currentReply = nullptr;
        // Disconnect slots so finished/readyRead from this reply are ignored
        reply->disconnect(this);
        reply->abort();
        reply->deleteLater();
    }
    m_busy = false;
    m_streamBuffer.clear();
}

void OllamaClient::onChatTimeout()
{
    if (!m_currentReply)
        return;

    QNetworkReply *reply = m_currentReply;
    m_currentReply = nullptr;
    m_busy = false;
    m_chatTimeout->stop();

    reply->disconnect(this);
    reply->abort();
    reply->deleteLater();
    m_streamBuffer.clear();

    emit connectionStatus(false);
    emit streamError(QStringLiteral("Request timed out"));
}

void OllamaClient::onChatReadyRead()
{
    QNetworkReply *reply = qobject_cast<QNetworkReply *>(sender());
    // Only process data from the active request
    if (!reply || reply != m_currentReply)
        return;

    m_streamBuffer.append(reply->readAll());

    if (m_streamBuffer.size() > kMaxStreamBufferBytes) {
        m_streamBuffer.clear();
        stop();
        emit streamError(QStringLiteral("Stream buffer exceeded safety limit"));
        return;
    }

    processStreamBuffer(false);
}

void OllamaClient::processStreamBuffer(bool finalDrain)
{
    int nl;
    while ((nl = m_streamBuffer.indexOf('\n')) >= 0) {
        QByteArray line = m_streamBuffer.left(nl).trimmed();
        m_streamBuffer.remove(0, nl + 1);

        if (line.isEmpty())
            continue;

        const QJsonDocument doc = QJsonDocument::fromJson(line);
        if (!doc.isObject()) {
            // Skip malformed line but keep going
            continue;
        }

        const QJsonObject obj = doc.object();
        const bool done = obj.value(QStringLiteral("done")).toBool();
        if (done)
            m_receivedDone = true;

        const QString content = obj.value(QStringLiteral("message"))
                                    .toObject()
                                    .value(QStringLiteral("content"))
                                    .toString();
        if (!content.isEmpty())
            emit streamChunk(content);
    }

    // Final drain: process remaining non-newline-terminated JSON object
    if (finalDrain && !m_streamBuffer.trimmed().isEmpty()) {
        QByteArray line = m_streamBuffer.trimmed();
        m_streamBuffer.clear();
        const QJsonDocument doc = QJsonDocument::fromJson(line);
        if (doc.isObject()) {
            const QJsonObject obj = doc.object();
            if (obj.value(QStringLiteral("done")).toBool())
                m_receivedDone = true;
            const QString content = obj.value(QStringLiteral("message"))
                                        .toObject()
                                        .value(QStringLiteral("content"))
                                        .toString();
            if (!content.isEmpty())
                emit streamChunk(content);
        }
    }
}

QString OllamaClient::extractErrorBody(QNetworkReply *reply)
{
    if (!reply)
        return {};
    const QByteArray body = reply->readAll();
    if (body.isEmpty())
        return {};

    const QJsonDocument doc = QJsonDocument::fromJson(body);
    if (doc.isObject()) {
        const QString err = doc.object().value(QStringLiteral("error")).toString();
        if (!err.isEmpty())
            return err;
    }
    // Fall back to raw body (trimmed)
    QString text = QString::fromUtf8(body).trimmed();
    if (text.size() > 400)
        text = text.left(400) + QStringLiteral("…");
    return text;
}

void OllamaClient::onChatFinished()
{
    QNetworkReply *reply = qobject_cast<QNetworkReply *>(sender());
    if (!reply)
        return;

    // Stale reply from a previous request that was already stopped/replaced
    if (reply != m_currentReply) {
        reply->deleteLater();
        return;
    }

    m_currentReply = nullptr;
    m_busy = false;
    m_chatTimeout->stop();

    const bool wasCancelled = m_userCancelled
                              || reply->error() == QNetworkReply::OperationCanceledError;
    m_userCancelled = false;

    if (wasCancelled) {
        reply->deleteLater();
        m_streamBuffer.clear();
        emit streamCancelled();
        return;
    }

    if (reply->error() != QNetworkReply::NoError) {
        const QString body = extractErrorBody(reply);
        const QString err = body.isEmpty() ? reply->errorString() : body;
        reply->deleteLater();
        m_streamBuffer.clear();

        // Connection-level failures update status; HTTP 4xx/5xx may still mean server is up
        const auto errCode = reply->error();
        if (errCode == QNetworkReply::ConnectionRefusedError
            || errCode == QNetworkReply::HostNotFoundError
            || errCode == QNetworkReply::TimeoutError
            || errCode == QNetworkReply::RemoteHostClosedError) {
            emit connectionStatus(false);
        }

        emit streamError(err);
        return;
    }

    // Drain any remaining bytes and parse final non-newline-terminated object (B07)
    m_streamBuffer.append(reply->readAll());
    reply->deleteLater();
    processStreamBuffer(true);

    emit streamFinished();
}
