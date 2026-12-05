#ifndef CHATMESSAGE_H
#define CHATMESSAGE_H

#include <QWidget>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFrame>
#include <QPushButton>
#include <QList>
#include <QTimer>

class ChatMessage : public QFrame
{
    Q_OBJECT

public:
    enum Role { User, Assistant, System };

    explicit ChatMessage(Role role, const QString &text, QWidget *parent = nullptr);

    void appendText(const QString &chunk);
    void setText(const QString &text);
    void finalize();                 // force immediate rebuild (call when stream ends)
    QString text() const;
    Role role() const { return m_role; }

    // API content can differ from display text (e.g. attachments)
    void setApiContent(const QString &content);
    QString apiContent() const;
    bool hasApiContent() const;

private:
    struct Segment {
        enum Type { Text, Code };
        Type type;
        QString language;
        QString content;
    };

    void rebuildContent();
    void scheduleRebuild();          // coalesce rapid stream updates
    void startThinkingAnimation();
    void stopThinkingAnimation();
    static QList<Segment> parseSegments(const QString &plain);
    static QString plainToHtml(const QString &plain);
    static QString applyInlineMarkdown(const QString &escaped);
    QWidget *createCodeBlock(const QString &language, const QString &code);

    Role m_role;
    QVBoxLayout *m_contentLayout = nullptr;
    QString m_fullText;
    QString m_apiContent;            // optional alternate content for API history
    QTimer *m_rebuildTimer = nullptr;
    bool m_rebuildPending = false;

    // Loading / thinking indicator (cycles 🤔 😑 😶 🤔 …)
    QTimer *m_thinkTimer = nullptr;
    QLabel *m_thinkLabel = nullptr;
    int m_thinkIndex = 0;
    bool m_thinking = false;
};

#endif // CHATMESSAGE_H
