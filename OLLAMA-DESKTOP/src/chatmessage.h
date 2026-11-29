#ifndef CHATMESSAGE_H
#define CHATMESSAGE_H

#include <QWidget>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFrame>

class ChatMessage : public QFrame
{
    Q_OBJECT

public:
    enum Role { User, Assistant, System };

    explicit ChatMessage(Role role, const QString &text, QWidget *parent = nullptr);

    void appendText(const QString &chunk);
    void setText(const QString &text);
    QString text() const;
    Role role() const { return m_role; }

private:
    void updateBodyDisplay();
    static QString plainToHtml(const QString &plain);

    Role m_role;
    QLabel *m_body;
    QString m_fullText; // always plain text (for history / API)
};

#endif // CHATMESSAGE_H
