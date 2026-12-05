#include "chatmessage.h"

#include <QFont>
#include <QSizePolicy>
#include <QRegularExpression>
#include <QClipboard>
#include <QApplication>
#include <QTimer>
#include <QFrame>

ChatMessage::ChatMessage(Role role, const QString &text, QWidget *parent)
    : QFrame(parent)
    , m_role(role)
    , m_fullText(text)
{
    setObjectName(role == User ? QStringLiteral("userBubble")
                               : QStringLiteral("assistantBubble"));
    setFrameShape(QFrame::NoFrame);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(14, 12, 14, 12);
    root->setSpacing(8);

    auto *roleLabel = new QLabel(role == User ? QStringLiteral("YOU")
                                              : QStringLiteral("OLLAMA"), this);
    roleLabel->setObjectName(QStringLiteral("roleLabel"));
    QFont roleFont = roleLabel->font();
    roleFont.setPointSize(10);
    roleFont.setBold(true);
    roleFont.setLetterSpacing(QFont::AbsoluteSpacing, 1.2);
    roleLabel->setFont(roleFont);

    m_contentLayout = new QVBoxLayout();
    m_contentLayout->setContentsMargins(0, 0, 0, 0);
    m_contentLayout->setSpacing(10);

    root->addWidget(roleLabel);
    root->addLayout(m_contentLayout);

    // Coalesce rebuilds during streaming (~12 fps max)
    m_rebuildTimer = new QTimer(this);
    m_rebuildTimer->setSingleShot(true);
    m_rebuildTimer->setInterval(80);
    connect(m_rebuildTimer, &QTimer::timeout, this, [this]() {
        m_rebuildPending = false;
        rebuildContent();
    });

    // Circular thinking emoji animation for empty assistant bubbles
    m_thinkTimer = new QTimer(this);
    m_thinkTimer->setInterval(450);
    connect(m_thinkTimer, &QTimer::timeout, this, [this]() {
        static const QStringList frames = {
            QStringLiteral("🤔"),
            QStringLiteral("😑"),
            QStringLiteral("😶"),
            QStringLiteral("🤔")
        };
        if (!m_thinkLabel)
            return;
        m_thinkIndex = (m_thinkIndex + 1) % frames.size();
        m_thinkLabel->setText(frames.at(m_thinkIndex));
    });

    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);

    if (role == Assistant && text.isEmpty())
        startThinkingAnimation();
    else
        rebuildContent();
}

void ChatMessage::scheduleRebuild()
{
    m_rebuildPending = true;
    if (!m_rebuildTimer->isActive())
        m_rebuildTimer->start();
}

void ChatMessage::startThinkingAnimation()
{
    m_thinking = true;
    m_thinkIndex = 0;
    if (!m_thinkLabel) {
        m_thinkLabel = new QLabel(this);
        m_thinkLabel->setObjectName(QStringLiteral("msgBody"));
        m_thinkLabel->setWordWrap(false);
        m_thinkLabel->setText(QStringLiteral("🤔"));
        QFont f = m_thinkLabel->font();
        f.setPointSize(18);
        m_thinkLabel->setFont(f);
        m_thinkLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    }
    // Ensure label is in the layout
    while (QLayoutItem *item = m_contentLayout->takeAt(0)) {
        if (QWidget *w = item->widget()) {
            if (w != m_thinkLabel)
                w->deleteLater();
        }
        delete item;
    }
    m_contentLayout->addWidget(m_thinkLabel);
    m_thinkLabel->show();
    if (!m_thinkTimer->isActive())
        m_thinkTimer->start();
}

void ChatMessage::stopThinkingAnimation()
{
    m_thinking = false;
    if (m_thinkTimer && m_thinkTimer->isActive())
        m_thinkTimer->stop();
    // Detach label from layout ownership so rebuild can clear cleanly;
    // keep the QObject child alive until message is destroyed.
    if (m_thinkLabel) {
        m_contentLayout->removeWidget(m_thinkLabel);
        m_thinkLabel->hide();
    }
}

void ChatMessage::finalize()
{
    stopThinkingAnimation();
    if (m_rebuildTimer->isActive())
        m_rebuildTimer->stop();
    m_rebuildPending = false;
    rebuildContent();
}

QList<ChatMessage::Segment> ChatMessage::parseSegments(const QString &plain)
{
    QList<Segment> segments;
    if (plain.isEmpty())
        return segments;

    // Opening fence: three-or-more backticks or tildes, optional language tag
    static const QRegularExpression fenceStart(
        QStringLiteral(R"(^(`{3,}|~{3,})([a-zA-Z0-9_+-]*)\s*$)"));

    const QStringList lines = plain.split(QLatin1Char('\n'));
    QString textBuf;
    bool inCode = false;
    QString lang;
    QString codeBuf;
    QChar fenceChar;   // '`' or '~'
    int fenceLen = 0;  // length of opening fence

    auto flushText = [&]() {
        if (!textBuf.isEmpty()) {
            Segment s;
            s.type = Segment::Text;
            s.content = textBuf;
            segments.append(s);
            textBuf.clear();
        }
    };

    for (int i = 0; i < lines.size(); ++i) {
        const QString &line = lines.at(i);

        if (!inCode) {
            QRegularExpressionMatch m = fenceStart.match(line);
            if (m.hasMatch()) {
                flushText();
                inCode = true;
                const QString fence = m.captured(1);
                fenceChar = fence.at(0);
                fenceLen = fence.size();
                lang = m.captured(2).trimmed();
                codeBuf.clear();
                continue;
            }
            if (!textBuf.isEmpty())
                textBuf += QLatin1Char('\n');
            textBuf += line;
        } else {
            // Closing fence must use the same character and be at least as long
            bool isClose = false;
            if (!line.isEmpty()) {
                int j = 0;
                while (j < line.size() && line.at(j) == fenceChar)
                    ++j;
                // only whitespace after the fence characters
                bool onlyWs = true;
                for (int k = j; k < line.size(); ++k) {
                    if (!line.at(k).isSpace()) {
                        onlyWs = false;
                        break;
                    }
                }
                if (j >= fenceLen && onlyWs)
                    isClose = true;
            }

            if (isClose) {
                Segment s;
                s.type = Segment::Code;
                s.language = lang.isEmpty() ? QStringLiteral("code") : lang;
                if (codeBuf.endsWith(QLatin1Char('\n')))
                    codeBuf.chop(1);
                s.content = codeBuf;
                segments.append(s);
                inCode = false;
                lang.clear();
                codeBuf.clear();
                fenceLen = 0;
                continue;
            }
            if (!codeBuf.isEmpty())
                codeBuf += QLatin1Char('\n');
            codeBuf += line;
        }
    }

    if (inCode) {
        // Unclosed fence: treat remaining as code
        Segment s;
        s.type = Segment::Code;
        s.language = lang.isEmpty() ? QStringLiteral("code") : lang;
        s.content = codeBuf;
        segments.append(s);
    } else {
        flushText();
    }
    return segments;
}

QString ChatMessage::plainToHtml(const QString &plain)
{
    const QStringList lines = plain.split(QLatin1Char('\n'));
    QStringList htmlLines;

    for (const QString &rawLine : lines) {
        QString line = rawLine;

        static const QRegularExpression headingRe(
            QStringLiteral(R"(^(#{1,4})\s+(.+)$)"));
        QRegularExpressionMatch hm = headingRe.match(line);
        if (hm.hasMatch()) {
            const int level = hm.captured(1).length();
            QString title = applyInlineMarkdown(hm.captured(2).toHtmlEscaped());
            int size = 18 - (level * 2);
            if (size < 12) size = 12;
            htmlLines.append(QStringLiteral(
                "<div style=\"font-size:%1px;font-weight:700;color:#e2e8f0;"
                "margin:10px 0 4px 0;letter-spacing:0.3px;\">%2</div>")
                .arg(size).arg(title));
            continue;
        }

        static const QRegularExpression olRe(
            QStringLiteral(R"(^(\d+)\.\s+(.+)$)"));
        QRegularExpressionMatch om = olRe.match(line);
        if (om.hasMatch()) {
            QString content = applyInlineMarkdown(om.captured(2).toHtmlEscaped());
            htmlLines.append(QStringLiteral(
                "<div style=\"margin:2px 0 2px 4px;\">"
                "<span style=\"color:#94a3b8;font-weight:600;min-width:22px;"
                "display:inline-block;\">%1.</span> %2</div>")
                .arg(om.captured(1), content));
            continue;
        }

        static const QRegularExpression ulRe(
            QStringLiteral(R"(^([-*+])\s+(.+)$)"));
        QRegularExpressionMatch um = ulRe.match(line);
        if (um.hasMatch()) {
            QString content = applyInlineMarkdown(um.captured(2).toHtmlEscaped());
            htmlLines.append(QStringLiteral(
                "<div style=\"margin:2px 0 2px 4px;\">"
                "<span style=\"color:#34d399;margin-right:6px;\">•</span>%1</div>")
                .arg(content));
            continue;
        }

        if (line.trimmed().isEmpty()) {
            htmlLines.append(QStringLiteral("<div style=\"height:6px;\"></div>"));
            continue;
        }

        htmlLines.append(applyInlineMarkdown(line.toHtmlEscaped()));
    }

    return htmlLines.join(QStringLiteral("<br>"));
}

QString ChatMessage::applyInlineMarkdown(const QString &escaped)
{
    QString html = escaped;

    static const QRegularExpression boldRe(
        QStringLiteral(R"((\*\*|__)(.+?)\1)"));
    html.replace(boldRe, QStringLiteral("<b>\\2</b>"));

    static const QRegularExpression italicRe(
        QStringLiteral(R"((?<!\*)\*(?!\*)(.+?)(?<!\*)\*(?!\*)|(?<!_)_(?!_)(.+?)(?<!_)_(?!_))"));
    html.replace(italicRe, QStringLiteral("<i>\\1\\2</i>"));

    static const QRegularExpression underRe(
        QStringLiteral(R"(~~(.+?)~~)"));
    html.replace(underRe, QStringLiteral("<s>\\1</s>"));

    static const QRegularExpression codeRe(
        QStringLiteral(R"(`([^`]+?)`)"));
    html.replace(codeRe, QStringLiteral(
        "<span style=\"font-family:monospace;background:rgba(255,255,255,0.10);"
        "padding:2px 6px;border-radius:4px;color:#e2e8f0;\">\\1</span>"));

    return html;
}

QWidget *ChatMessage::createCodeBlock(const QString &language, const QString &code)
{
    auto *box = new QFrame(this);
    box->setObjectName(QStringLiteral("codeBlock"));
    box->setFrameShape(QFrame::NoFrame);

    auto *v = new QVBoxLayout(box);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);

    auto *header = new QWidget(box);
    header->setObjectName(QStringLiteral("codeHeader"));
    auto *h = new QHBoxLayout(header);
    h->setContentsMargins(12, 6, 8, 6);
    h->setSpacing(8);

    QString displayLang = language.trimmed();
    if (displayLang.isEmpty() || displayLang.toLower() == QLatin1String("code"))
        displayLang = QStringLiteral("CODE");
    else
        displayLang = displayLang.toUpper();

    auto *langLabel = new QLabel(displayLang, header);
    langLabel->setObjectName(QStringLiteral("codeLang"));
    QFont lf = langLabel->font();
    lf.setPointSize(10);
    lf.setBold(true);
    lf.setLetterSpacing(QFont::AbsoluteSpacing, 0.8);
    langLabel->setFont(lf);

    h->addWidget(langLabel);
    h->addStretch();

    auto *copyBtn = new QPushButton(QStringLiteral("Copy"), header);
    copyBtn->setObjectName(QStringLiteral("codeCopyBtn"));
    copyBtn->setCursor(Qt::PointingHandCursor);
    copyBtn->setFixedHeight(26);
    copyBtn->setMinimumWidth(56);

    const QString codeToCopy = code;
    connect(copyBtn, &QPushButton::clicked, this, [copyBtn, codeToCopy]() {
        if (QClipboard *cb = QApplication::clipboard()) {
            cb->setText(codeToCopy);
            copyBtn->setText(QStringLiteral("Copied!"));
            QTimer::singleShot(1600, copyBtn, [copyBtn]() {
                if (copyBtn)
                    copyBtn->setText(QStringLiteral("Copy"));
            });
        }
    });

    h->addWidget(copyBtn);
    v->addWidget(header);

    auto *codeLabel = new QLabel(box);
    codeLabel->setObjectName(QStringLiteral("codeBody"));
    codeLabel->setTextInteractionFlags(Qt::TextSelectableByMouse
                                       | Qt::TextSelectableByKeyboard);
    codeLabel->setWordWrap(false);
    codeLabel->setTextFormat(Qt::PlainText);
    codeLabel->setText(code);

    QFont mono;
    mono.setFamilies({QStringLiteral("JetBrains Mono"),
                      QStringLiteral("Fira Code"),
                      QStringLiteral("Cascadia Code"),
                      QStringLiteral("Consolas"),
                      QStringLiteral("Courier New"),
                      QStringLiteral("monospace")});
    mono.setPointSize(12);
    mono.setStyleHint(QFont::Monospace);
    codeLabel->setFont(mono);

    auto *bodyWrap = new QWidget(box);
    bodyWrap->setObjectName(QStringLiteral("codeBodyWrap"));
    auto *bodyLay = new QVBoxLayout(bodyWrap);
    bodyLay->setContentsMargins(14, 12, 14, 12);
    bodyLay->addWidget(codeLabel);
    v->addWidget(bodyWrap);

    return box;
}

void ChatMessage::rebuildContent()
{
    // Avoid flicker: freeze updates while we tear down / rebuild
    setUpdatesEnabled(false);

    while (QLayoutItem *item = m_contentLayout->takeAt(0)) {
        if (QWidget *w = item->widget())
            w->deleteLater();
        delete item;
    }

    if (m_role == User) {
        auto *lab = new QLabel(this);
        lab->setObjectName(QStringLiteral("msgBody"));
        lab->setWordWrap(true);
        lab->setTextInteractionFlags(Qt::TextSelectableByMouse
                                     | Qt::TextSelectableByKeyboard);
        lab->setTextFormat(Qt::RichText);
        lab->setText(m_fullText.toHtmlEscaped()
                         .replace(QLatin1Char('\n'), QStringLiteral("<br>")));
        QFont f = lab->font();
        f.setPointSize(13);
        lab->setFont(f);
        m_contentLayout->addWidget(lab);
        setUpdatesEnabled(true);
        return;
    }

    const QList<Segment> segs = parseSegments(m_fullText);

    if (segs.isEmpty()) {
        // Keep thinking animation if still waiting for first token
        if (m_thinking && m_thinkLabel) {
            m_contentLayout->addWidget(m_thinkLabel);
            setUpdatesEnabled(true);
            return;
        }
        auto *lab = new QLabel(this);
        lab->setObjectName(QStringLiteral("msgBody"));
        lab->setWordWrap(true);
        lab->setText(QStringLiteral("🤔"));
        QFont f = lab->font();
        f.setPointSize(18);
        lab->setFont(f);
        m_contentLayout->addWidget(lab);
        setUpdatesEnabled(true);
        return;
    }

    for (const Segment &seg : segs) {
        if (seg.type == Segment::Text) {
            if (seg.content.trimmed().isEmpty())
                continue;
            auto *lab = new QLabel(this);
            lab->setObjectName(QStringLiteral("msgBody"));
            lab->setWordWrap(true);
            lab->setTextInteractionFlags(Qt::TextSelectableByMouse
                                         | Qt::TextSelectableByKeyboard
                                         | Qt::LinksAccessibleByMouse);
            lab->setTextFormat(Qt::RichText);
            lab->setOpenExternalLinks(true);
            lab->setText(plainToHtml(seg.content));
            QFont f = lab->font();
            f.setPointSize(13);
            lab->setFont(f);
            m_contentLayout->addWidget(lab);
        } else {
            m_contentLayout->addWidget(createCodeBlock(seg.language, seg.content));
        }
    }

    setUpdatesEnabled(true);
    updateGeometry();
}

void ChatMessage::appendText(const QString &chunk)
{
    if (m_thinking && !chunk.isEmpty())
        stopThinkingAnimation();
    m_fullText += chunk;
    // Throttle: do not rebuild on every token — schedule coalesced update
    scheduleRebuild();
}

void ChatMessage::setText(const QString &text)
{
    m_fullText = text;
    finalize();
}

QString ChatMessage::text() const
{
    return m_fullText;
}

void ChatMessage::setApiContent(const QString &content)
{
    m_apiContent = content;
}

QString ChatMessage::apiContent() const
{
    return m_apiContent.isEmpty() ? m_fullText : m_apiContent;
}

bool ChatMessage::hasApiContent() const
{
    return !m_apiContent.isEmpty();
}

