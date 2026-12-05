#ifndef OLLAMACLIENT_H
#define OLLAMACLIENT_H

#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QJsonArray>
#include <QJsonObject>
#include <QStringList>
#include <QTimer>

class OllamaClient : public QObject
{
    Q_OBJECT

public:
    explicit OllamaClient(QObject *parent = nullptr);

    void setBaseUrl(const QString &url);
    QString baseUrl() const;

    void listModels();
    void chat(const QString &model,
              const QJsonArray &messages,
              bool stream = true);
    void stop();

    bool isBusy() const;

    void setRequestTimeoutMs(int ms);
    int requestTimeoutMs() const;

signals:
    void modelsReady(const QStringList &models);
    void modelsFailed(const QString &error);
    void streamChunk(const QString &text);
    void streamFinished();
    void streamCancelled();
    void streamError(const QString &error);
    void connectionStatus(bool online);

private slots:
    void onModelsFinished();
    void onChatReadyRead();
    void onChatFinished();
    void onChatTimeout();

private:
    void processStreamBuffer(bool finalDrain);
    void cleanupReply(QNetworkReply *reply);
    static QString extractErrorBody(QNetworkReply *reply);

    QNetworkAccessManager *m_nam = nullptr;
    QNetworkReply *m_currentReply = nullptr;
    QNetworkReply *m_modelsReply = nullptr;
    QString m_baseUrl = QStringLiteral("http://127.0.0.1:11434");
    QByteArray m_streamBuffer;
    bool m_busy = false;
    bool m_userCancelled = false;
    bool m_receivedDone = false;
    int m_requestTimeoutMs = 120000; // 2 minutes
    QTimer *m_chatTimeout = nullptr;
    static constexpr int kMaxStreamBufferBytes = 2 * 1024 * 1024;
};

#endif // OLLAMACLIENT_H
