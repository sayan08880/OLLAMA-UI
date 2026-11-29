#ifndef OLLAMACLIENT_H
#define OLLAMACLIENT_H

#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QJsonArray>
#include <QJsonObject>
#include <QStringList>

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

signals:
    void modelsReady(const QStringList &models);
    void modelsFailed(const QString &error);
    void streamChunk(const QString &text);
    void streamFinished();
    void streamError(const QString &error);
    void connectionStatus(bool online);

private slots:
    void onModelsFinished();
    void onChatReadyRead();
    void onChatFinished();

private:
    QNetworkAccessManager *m_nam;
    QNetworkReply *m_currentReply = nullptr;
    QString m_baseUrl = QStringLiteral("http://127.0.0.1:11434");
    QByteArray m_streamBuffer;
    bool m_busy = false;
};

#endif // OLLAMACLIENT_H
