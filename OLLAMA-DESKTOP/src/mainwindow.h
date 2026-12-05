#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QTextEdit>
#include <QPushButton>
#include <QComboBox>
#include <QLabel>
#include <QFrame>
#include <QJsonArray>
#include <QList>

#include "ollamaclient.h"
#include "chatmessage.h"

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void onSendClicked();
    void onNewChat();
    void onClearChat();
    void onAttachFile();
    void onRemoveAttachment();
    void onStopGeneration();
    void onModelsReady(const QStringList &models);
    void onModelsFailed(const QString &error);
    void onStreamChunk(const QString &text);
    void onStreamFinished();
    void onStreamCancelled();
    void onStreamError(const QString &error);
    void onConnectionStatus(bool online);
    void onModelChanged(int index);
    void refreshModels();

private:
    void setupUi();
    void applyStyle();
    void addMessage(ChatMessage::Role role, const QString &text);
    void scrollToBottom();
    void setGenerating(bool generating);
    void showWelcome(bool show);
    void updateAttachmentUi();
    QString loadFileContent(const QString &path, QString *errorOut) const;
    QString extractPdfText(const QString &path, QString *errorOut) const;
    QString extractDocxText(const QString &path, QString *errorOut) const;
    QString extractXlsxText(const QString &path, QString *errorOut) const;
    QString extractWithExternalTool(const QString &program, const QStringList &args,
                                    const QString &path, QString *errorOut) const;
    static QString stripXmlToText(const QString &xml);
    QJsonArray buildMessageHistory() const;

    // UI
    QWidget *m_central = nullptr;
    QFrame *m_topBar = nullptr;
    QLabel *m_logoLabel = nullptr;
    QLabel *m_statusDot = nullptr;
    QComboBox *m_modelCombo = nullptr;
    QPushButton *m_attachBtn = nullptr;
    QPushButton *m_clearBtn = nullptr;
    QPushButton *m_refreshBtn = nullptr;

    QScrollArea *m_scroll = nullptr;
    QWidget *m_scrollContent = nullptr;
    QVBoxLayout *m_messagesLayout = nullptr;
    QWidget *m_welcome = nullptr;

    QFrame *m_inputBar = nullptr;
    QWidget *m_attachChip = nullptr;
    QLabel *m_attachLabel = nullptr;
    QPushButton *m_attachRemoveBtn = nullptr;
    QTextEdit *m_input = nullptr;
    QPushButton *m_sendBtn = nullptr;

    // Logic
    OllamaClient *m_client = nullptr;
    QList<ChatMessage *> m_messages;
    ChatMessage *m_currentAssistant = nullptr;
    QString m_currentModel;
    bool m_generating = false;

    // Attachment (one file at a time)
    QString m_attachedPath;
    QString m_attachedName;
    QString m_attachedContent;
};

#endif // MAINWINDOW_H
