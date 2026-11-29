#include "chatmessage.h"

#include <QFont>
#include <QSizePolicy>
#include <QRegularExpression>

ChatMessage::ChatMessage(Role role, const QString &text, QWidget *parent)
    : QFrame(parent)
    , m_role(role)
    , m_fullText(text)
{
    setObjectName(role == User ? QStringLiteral("userBubble")
                               : QStringLiteral("assistantBubble"));
    setFrameShape(QFrame::NoFrame);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->setSpacing(6);

    auto *roleLabel = new QLabel(role == User ? QStringLiteral("YOU")
                                              : QStringLiteral("OLLAMA"), this);
    roleLabel->setObjectName(QStringLiteral("roleLabel"));
    QFont roleFont = roleLabel->font();
    roleFont.setPointSize(10);
    roleFont.setBold(true);
    roleFont.setLetterSpacing(QFont::AbsoluteSpacing, 1.2);
    roleLabel->setFont(roleFont);

    m_body = new QLabel(this);
    m_body->setObjectName(QStringLiteral("msgBody"));
    m_body->setWordWrap(true);
    m_body->setTextInteractionFlags(Qt::TextSelectableByMouse
                                    | Qt::TextSelectableByKeyboard
                                    | Qt::LinksAccessibleByMouse);
    m_body->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
    m_body->setTextFormat(Qt::RichText);
    m_body->setOpenExternalLinks(true);

    QFont bodyFont = m_body->font();
    bodyFont.setPointSize(13);
    m_body->setFont(bodyFont);

    layout->addWidget(roleLabel);
    layout->addWidget(m_body);

    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
    updateBodyDisplay();
}

QString ChatMessage::plainToHtml(const QString &plain)
{
    // Escape HTML special characters first
    QString html = plain.toHtmlEscaped();

    // Convert newlines to <br>
    html.replace(QLatin1Char('\n'), QStringLiteral("<br>"));

    // **bold** or __bold__  →  <b>…</b>
    static const QRegularExpression boldRe(
        QStringLiteral(R"((\*\*|__)(.+?)\1)"));
    html.replace(boldRe, QStringLiteral("<b>\\2</b>"));

    // *italic* or _italic_  →  <i>…</i>
    static const QRegularExpression italicRe(
        QStringLiteral(R"((?<!\*)\*(?!\*)(.+?)(?<!\*)\*(?!\*)|(?<!_)_(?!_)(.+?)(?<!_)_(?!_))"));
    html.replace(italicRe, QStringLiteral("<i>\\1\\2</i>"));

    // ~~text~~ → underline (user requested underline support)
    static const QRegularExpression underRe(
        QStringLiteral(R"(~~(.+?)~~)"));
    html.replace(underRe, QStringLiteral("<u>\\1</u>"));

    // `inline code` → monospace
    static const QRegularExpression codeRe(
        QStringLiteral(R"(`([^`]+?)`)"));
    html.replace(codeRe, QStringLiteral(
        "<span style=\"font-family:monospace;background:rgba(255,255,255,0.08);"
        "padding:1px 4px;border-radius:3px;\">\\1</span>"));

    return html;
}

void ChatMessage::updateBodyDisplay()
{
    if (m_role == Assistant || m_role == System) {
        m_body->setText(plainToHtml(m_fullText));
    } else {
        // User messages: escaped plain so * in paths stay literal
        m_body->setText(m_fullText.toHtmlEscaped().replace(QLatin1Char('\n'),
                                                           QStringLiteral("<br>")));
    }
}

void ChatMessage::appendText(const QString &chunk)
{
    m_fullText += chunk;
    updateBodyDisplay();
}

void ChatMessage::setText(const QString &text)
{
    m_fullText = text;
    updateBodyDisplay();
}

QString ChatMessage::text() const
{
    return m_fullText;
}
