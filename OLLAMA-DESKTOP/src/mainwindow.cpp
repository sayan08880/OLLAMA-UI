#include "mainwindow.h"

#include <QApplication>
#include <QKeyEvent>
#include <QEvent>
#include <QCloseEvent>
#include <QScrollBar>
#include <QTimer>
#include <QMessageBox>
#include <QFont>
#include <QIcon>
#include <QSizePolicy>
#include <QSpacerItem>
#include <QJsonObject>
#include <QStyle>
#include <QFileDialog>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>
#include <QMimeDatabase>
#include <QMimeType>
#include <QProcess>
#include <QStandardPaths>
#include <QXmlStreamReader>
#include <QTemporaryDir>
#include <QDir>
#include <QRegularExpression>
#include <QMap>
#include <QHash>
#include <QLineEdit>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_client(new OllamaClient(this))
{
    setWindowTitle(QStringLiteral("OLLAMA DESKTOP"));
    resize(980, 720);
    setMinimumSize(640, 480);

    setupUi();
    applyStyle();

    connect(m_client, &OllamaClient::modelsReady, this, &MainWindow::onModelsReady);
    connect(m_client, &OllamaClient::modelsFailed, this, &MainWindow::onModelsFailed);
    connect(m_client, &OllamaClient::streamChunk, this, &MainWindow::onStreamChunk);
    connect(m_client, &OllamaClient::streamFinished, this, &MainWindow::onStreamFinished);
    connect(m_client, &OllamaClient::streamCancelled, this, &MainWindow::onStreamCancelled);
    connect(m_client, &OllamaClient::streamError, this, &MainWindow::onStreamError);
    connect(m_client, &OllamaClient::connectionStatus, this, &MainWindow::onConnectionStatus);

    // Initial model fetch
    QTimer::singleShot(300, this, &MainWindow::refreshModels);
}

MainWindow::~MainWindow()
{
    if (m_generating)
        m_client->stop();
}

void MainWindow::setupUi()
{
    m_central = new QWidget(this);
    setCentralWidget(m_central);

    auto *root = new QVBoxLayout(m_central);
    root->setContentsMargins(14, 12, 14, 14);
    root->setSpacing(12);

    // ── Top bar ──
    m_topBar = new QFrame(m_central);
    m_topBar->setObjectName(QStringLiteral("topBar"));
    m_topBar->setFixedHeight(56);
    auto *topLay = new QHBoxLayout(m_topBar);
    topLay->setContentsMargins(14, 0, 10, 0);
    topLay->setSpacing(12);

    m_logoLabel = new QLabel(QStringLiteral("OLLAMA"), m_topBar);
    m_logoLabel->setObjectName(QStringLiteral("logoLabel"));
    QFont logoFont = m_logoLabel->font();
    logoFont.setPointSize(14);
    logoFont.setBold(true);
    logoFont.setLetterSpacing(QFont::AbsoluteSpacing, 1.5);
    m_logoLabel->setFont(logoFont);

    m_statusDot = new QLabel(m_topBar);
    m_statusDot->setObjectName(QStringLiteral("statusDot"));
    m_statusDot->setFixedSize(10, 10);
    m_statusDot->setToolTip(QStringLiteral("OLLAMA CONNECTION STATUS"));

    m_modelCombo = new QComboBox(m_topBar);
    m_modelCombo->setObjectName(QStringLiteral("modelCombo"));
    m_modelCombo->setFixedHeight(36);          // same height as icon buttons
    m_modelCombo->setMinimumWidth(110);
    m_modelCombo->setMaximumWidth(140);
    m_modelCombo->setAttribute(Qt::WA_StyledBackground, true);
    // Editable + read-only line edit so closed state always shows "MODEL"
    m_modelCombo->setEditable(true);
    if (QLineEdit *le = m_modelCombo->lineEdit()) {
        le->setReadOnly(true);
        le->setAlignment(Qt::AlignCenter);
        le->setText(QStringLiteral("MODEL"));
        le->setFocusPolicy(Qt::NoFocus);
        le->setFrame(false);
        le->setAttribute(Qt::WA_StyledBackground, true);
    }
    m_modelCombo->setInsertPolicy(QComboBox::NoInsert);
    m_modelCombo->setFrame(false);
    m_modelCombo->addItem(QStringLiteral("LOADING..."));
    m_modelCombo->setToolTip(QStringLiteral("CLICK TO SELECT MODEL"));
    connect(m_modelCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onModelChanged);
    // After popup closes / selection, force closed label back to "MODEL"
    connect(m_modelCombo, &QComboBox::activated, this, [this](int) {
        if (QLineEdit *le = m_modelCombo->lineEdit())
            le->setText(QStringLiteral("MODEL"));
    });

    m_refreshBtn = new QPushButton(QStringLiteral("↻"), m_topBar);
    m_refreshBtn->setObjectName(QStringLiteral("iconBtn"));
    m_refreshBtn->setFixedSize(36, 36);
    m_refreshBtn->setToolTip(QStringLiteral("REFRESH MODELS"));
    connect(m_refreshBtn, &QPushButton::clicked, this, &MainWindow::refreshModels);

    // File attach button (replaces previous New Chat "+" button)
    m_attachBtn = new QPushButton(QStringLiteral("📎"), m_topBar);
    m_attachBtn->setObjectName(QStringLiteral("iconBtn"));
    m_attachBtn->setFixedSize(36, 36);
    m_attachBtn->setToolTip(QStringLiteral(
        "ATTACH FILE — TEXT, CODE, PDF, DOCX, XLSX (CTRL+SHIFT+A)"));
    connect(m_attachBtn, &QPushButton::clicked, this, &MainWindow::onAttachFile);

    m_clearBtn = new QPushButton(QStringLiteral("⌫"), m_topBar);
    m_clearBtn->setObjectName(QStringLiteral("iconBtn"));
    m_clearBtn->setFixedSize(36, 36);
    m_clearBtn->setToolTip(QStringLiteral("CLEAR / NEW CHAT (CTRL+L)"));
    connect(m_clearBtn, &QPushButton::clicked, this, &MainWindow::onClearChat);

    topLay->addWidget(m_logoLabel);
    topLay->addSpacing(8);
    topLay->addWidget(m_statusDot);
    topLay->addWidget(m_modelCombo);
    topLay->addStretch();
    topLay->addWidget(m_refreshBtn);
    topLay->addWidget(m_attachBtn);
    topLay->addWidget(m_clearBtn);

    // ── Chat area ──
    m_scroll = new QScrollArea(m_central);
    m_scroll->setObjectName(QStringLiteral("chatScroll"));
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    m_scrollContent = new QWidget;
    m_scrollContent->setObjectName(QStringLiteral("scrollContent"));
    m_messagesLayout = new QVBoxLayout(m_scrollContent);
    m_messagesLayout->setContentsMargins(8, 16, 8, 24);
    m_messagesLayout->setSpacing(14);

    // Welcome widget
    m_welcome = new QWidget(m_scrollContent);
    m_welcome->setObjectName(QStringLiteral("welcome"));
    auto *welLay = new QVBoxLayout(m_welcome);
    welLay->setAlignment(Qt::AlignCenter);
    auto *welTitle = new QLabel(QStringLiteral("WHAT CAN I HELP WITH?"), m_welcome);
    welTitle->setObjectName(QStringLiteral("welcomeTitle"));
    welTitle->setAlignment(Qt::AlignCenter);
    QFont wt = welTitle->font();
    wt.setPointSize(22);
    wt.setBold(true);
    welTitle->setFont(wt);
    auto *welSub = new QLabel(QStringLiteral("START TYPING, ATTACH A FILE, OR SELECT A MODEL"), m_welcome);
    welSub->setObjectName(QStringLiteral("welcomeSub"));
    welSub->setAlignment(Qt::AlignCenter);
    welLay->addStretch();
    welLay->addWidget(welTitle);
    welLay->addWidget(welSub);
    welLay->addStretch();
    m_messagesLayout->addWidget(m_welcome);
    m_messagesLayout->addStretch();

    m_scroll->setWidget(m_scrollContent);

    // ── Input bar ──
    m_inputBar = new QFrame(m_central);
    m_inputBar->setObjectName(QStringLiteral("inputBar"));
    m_inputBar->setMinimumHeight(64);
    auto *inputOuter = new QVBoxLayout(m_inputBar);
    inputOuter->setContentsMargins(12, 8, 12, 10);
    inputOuter->setSpacing(6);

    // Attachment chip (hidden until a file is attached)
    m_attachChip = new QWidget(m_inputBar);
    m_attachChip->setObjectName(QStringLiteral("attachChip"));
    m_attachChip->setVisible(false);
    auto *chipLay = new QHBoxLayout(m_attachChip);
    chipLay->setContentsMargins(8, 4, 4, 4);
    chipLay->setSpacing(6);
    m_attachLabel = new QLabel(m_attachChip);
    m_attachLabel->setObjectName(QStringLiteral("attachLabel"));
    m_attachRemoveBtn = new QPushButton(QStringLiteral("✕"), m_attachChip);
    m_attachRemoveBtn->setObjectName(QStringLiteral("attachRemoveBtn"));
    m_attachRemoveBtn->setFixedSize(22, 22);
    m_attachRemoveBtn->setToolTip(QStringLiteral("REMOVE ATTACHMENT"));
    connect(m_attachRemoveBtn, &QPushButton::clicked, this, &MainWindow::onRemoveAttachment);
    chipLay->addWidget(m_attachLabel, 1);
    chipLay->addWidget(m_attachRemoveBtn);

    auto *inputRow = new QHBoxLayout;
    inputRow->setContentsMargins(0, 0, 0, 0);
    inputRow->setSpacing(10);

    m_input = new QTextEdit(m_inputBar);
    m_input->setObjectName(QStringLiteral("userInput"));
    m_input->setPlaceholderText(QStringLiteral("MESSAGE...  (Enter to send · Shift+Enter for new line)"));
    m_input->setAcceptRichText(false);
    m_input->setFixedHeight(44);
    m_input->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_input->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_input->installEventFilter(this);   // Enter → send

    m_sendBtn = new QPushButton(QStringLiteral("➤"), m_inputBar);
    m_sendBtn->setObjectName(QStringLiteral("sendBtn"));
    m_sendBtn->setFixedSize(44, 44);
    m_sendBtn->setToolTip(QStringLiteral("SEND (ENTER)  ·  STOP (ESC)"));
    connect(m_sendBtn, &QPushButton::clicked, this, &MainWindow::onSendClicked);

    inputRow->addWidget(m_input, 1);
    inputRow->addWidget(m_sendBtn);

    inputOuter->addWidget(m_attachChip);
    inputOuter->addLayout(inputRow);

    root->addWidget(m_topBar);
    root->addWidget(m_scroll, 1);
    root->addWidget(m_inputBar);

    m_input->setFocus();
}

void MainWindow::applyStyle()
{
    // Glassmorphism-inspired dark theme matching the web UI palette
    const QString qss = QStringLiteral(R"(
        QMainWindow, QWidget#centralWidget {
            background-color: #07070d;
            color: #f1f2f8;
        }
        QWidget {
            background-color: transparent;
            color: #f1f2f8;
            font-family: "Inter", "Noto Sans", "Segoe UI", sans-serif;
        }

        /* Top bar – frosted glass look */
        QFrame#topBar {
            background-color: rgba(255, 255, 255, 0.06);
            border: 1px solid rgba(255, 255, 255, 0.14);
            border-radius: 16px;
        }
        QLabel#logoLabel {
            color: #34d399;
            background: transparent;
        }
        QLabel#statusDot {
            background-color: #737a93;
            border-radius: 5px;
            border: none;
        }
        QLabel#statusDot[online="true"] {
            background-color: #34d399;
        }
        QLabel#statusDot[online="false"] {
            background-color: #f87171;
        }

        QComboBox#modelCombo {
            background-color: rgba(255, 255, 255, 0.06);
            border: 1px solid rgba(255, 255, 255, 0.10);
            border-radius: 10px;              /* same curve as right-side icon buttons */
            padding: 0px 8px 0px 12px;
            color: #aab0c4;
            min-height: 36px;
            max-height: 36px;
            font-weight: 600;
            letter-spacing: 1px;
        }
        QComboBox#modelCombo:hover {
            background-color: rgba(255, 255, 255, 0.12);
            color: #f1f2f8;
        }
        QComboBox#modelCombo::drop-down {
            subcontrol-origin: padding;
            subcontrol-position: center right;
            border: none;
            width: 18px;
            border-top-right-radius: 10px;
            border-bottom-right-radius: 10px;
        }
        QComboBox#modelCombo::down-arrow {
            width: 0;
            height: 0;
            border: none;
            image: none;
        }
        QComboBox#modelCombo QLineEdit {
            background: transparent;
            border: none;
            border-radius: 10px;             /* match outer + icon buttons */
            color: #aab0c4;
            font-weight: 600;
            letter-spacing: 1.2px;
            padding: 0;
            selection-background-color: transparent;
        }
        QComboBox#modelCombo:hover QLineEdit {
            color: #f1f2f8;
        }
        QComboBox QAbstractItemView {
            background-color: #141420;
            border: 1px solid rgba(255, 255, 255, 0.14);
            border-radius: 10px;
            selection-background-color: rgba(52, 211, 153, 0.25);
            color: #f1f2f8;
            outline: none;
            padding: 4px;
        }

        QPushButton#iconBtn {
            background-color: rgba(255, 255, 255, 0.06);
            border: 1px solid rgba(255, 255, 255, 0.10);
            border-radius: 10px;
            color: #aab0c4;
            font-size: 16px;
            font-weight: bold;
        }
        QPushButton#iconBtn:hover {
            background-color: rgba(255, 255, 255, 0.12);
            color: #f1f2f8;
            border-color: rgba(255, 255, 255, 0.20);
        }
        QPushButton#iconBtn:pressed {
            background-color: rgba(255, 255, 255, 0.16);
        }

        /* Chat scroll */
        QScrollArea#chatScroll {
            background: transparent;
            border: none;
        }
        QWidget#scrollContent {
            background: transparent;
        }
        QScrollBar:vertical {
            background: transparent;
            width: 8px;
            margin: 0;
        }
        QScrollBar::handle:vertical {
            background: rgba(255, 255, 255, 0.15);
            border-radius: 4px;
            min-height: 30px;
        }
        QScrollBar::handle:vertical:hover {
            background: rgba(255, 255, 255, 0.25);
        }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
            height: 0;
        }

        /* Welcome */
        QLabel#welcomeTitle {
            color: #f1f2f8;
            background: transparent;
        }
        QLabel#welcomeSub {
            color: #737a93;
            background: transparent;
            font-size: 13px;
            letter-spacing: 1px;
        }

        /* Message bubbles */
        QFrame#userBubble {
            background-color: rgba(52, 211, 153, 0.12);
            border: 1px solid rgba(52, 211, 153, 0.25);
            border-radius: 14px;
            margin-left: 80px;
        }
        QFrame#assistantBubble {
            background-color: rgba(255, 255, 255, 0.055);
            border: 1px solid rgba(255, 255, 255, 0.10);
            border-radius: 14px;
            margin-right: 80px;
        }
        QLabel#roleLabel {
            color: #6ee7b7;
            background: transparent;
        }
        QFrame#assistantBubble QLabel#roleLabel {
            color: #a78bfa;
        }
        QLabel#msgBody {
            color: #f1f2f8;
            background: transparent;
            line-height: 1.45;
        }

        /* ── Code blocks (fenced ```) ── */
        QFrame#codeBlock {
            background-color: #0d1117;
            border: 1px solid rgba(255, 255, 255, 0.12);
            border-radius: 10px;
            margin-top: 4px;
            margin-bottom: 4px;
        }
        QWidget#codeHeader {
            background-color: rgba(255, 255, 255, 0.06);
            border-top-left-radius: 10px;
            border-top-right-radius: 10px;
            border-bottom: 1px solid rgba(255, 255, 255, 0.08);
        }
        QLabel#codeLang {
            color: #94a3b8;
            background: transparent;
            letter-spacing: 0.5px;
        }
        QPushButton#codeCopyBtn {
            background-color: rgba(255, 255, 255, 0.08);
            border: 1px solid rgba(255, 255, 255, 0.12);
            border-radius: 6px;
            color: #cbd5e1;
            font-size: 11px;
            font-weight: 600;
            padding: 2px 10px;
        }
        QPushButton#codeCopyBtn:hover {
            background-color: rgba(52, 211, 153, 0.20);
            border-color: rgba(52, 211, 153, 0.45);
            color: #6ee7b7;
        }
        QPushButton#codeCopyBtn:pressed {
            background-color: rgba(52, 211, 153, 0.30);
        }
        QWidget#codeBodyWrap {
            background-color: #0d1117;
            border-bottom-left-radius: 10px;
            border-bottom-right-radius: 10px;
        }
        QLabel#codeBody {
            color: #e2e8f0;
            background: transparent;
            font-family: "JetBrains Mono", "Fira Code", "Cascadia Code", "Consolas", "Courier New", monospace;
            line-height: 1.5;
        }

        /* Input bar */
        QFrame#inputBar {
            background-color: rgba(255, 255, 255, 0.06);
            border: 1px solid rgba(255, 255, 255, 0.14);
            border-radius: 18px;
        }
        QTextEdit#userInput {
            background: transparent;
            border: none;
            color: #f1f2f8;
            font-size: 14px;
            padding: 6px 4px;
            selection-background-color: rgba(52, 211, 153, 0.35);
        }
        QTextEdit#userInput:focus {
            outline: none;
        }

        QWidget#attachChip {
            background-color: rgba(52, 211, 153, 0.12);
            border: 1px solid rgba(52, 211, 153, 0.30);
            border-radius: 10px;
        }
        QLabel#attachLabel {
            color: #6ee7b7;
            background: transparent;
            font-size: 12px;
        }
        QPushButton#attachRemoveBtn {
            background-color: rgba(255, 255, 255, 0.08);
            border: none;
            border-radius: 6px;
            color: #aab0c4;
            font-size: 11px;
            font-weight: bold;
        }
        QPushButton#attachRemoveBtn:hover {
            background-color: rgba(248, 113, 113, 0.35);
            color: #fecaca;
        }

        QPushButton#sendBtn {
            background: qlineargradient(x1:0, y1:0, x2:1, y2:1,
                                        stop:0 #34d399, stop:1 #059669);
            border: none;
            border-radius: 12px;
            color: #07070d;
            font-size: 18px;
            font-weight: bold;
        }
        QPushButton#sendBtn:hover {
            background: qlineargradient(x1:0, y1:0, x2:1, y2:1,
                                        stop:0 #6ee7b7, stop:1 #34d399);
        }
        QPushButton#sendBtn:pressed {
            background: #059669;
        }
        QPushButton#sendBtn[stopMode="true"] {
            background: qlineargradient(x1:0, y1:0, x2:1, y2:1,
                                        stop:0 #f87171, stop:1 #dc2626);
            color: #fff;
        }
        QPushButton#sendBtn[stopMode="true"]:hover {
            background: #f87171;
        }
    )");

    setStyleSheet(qss);
    m_central->setObjectName(QStringLiteral("centralWidget"));
}

void MainWindow::addMessage(ChatMessage::Role role, const QString &text)
{
    showWelcome(false);

    // Remove the stretch at the end, insert message, re-add stretch
    if (m_messagesLayout->count() > 0) {
        QLayoutItem *last = m_messagesLayout->itemAt(m_messagesLayout->count() - 1);
        if (last && last->spacerItem()) {
            m_messagesLayout->removeItem(last);
            delete last;
        }
    }

    auto *msg = new ChatMessage(role, text, m_scrollContent);
    m_messages.append(msg);
    m_messagesLayout->addWidget(msg);
    m_messagesLayout->addStretch();

    if (role == ChatMessage::Assistant)
        m_currentAssistant = msg;

    QTimer::singleShot(30, this, &MainWindow::scrollToBottom);
}

void MainWindow::scrollToBottom()
{
    // Force layout so maximum is up-to-date, then scroll
    if (m_scrollContent)
        m_scrollContent->adjustSize();
    QScrollBar *bar = m_scroll->verticalScrollBar();
    bar->setValue(bar->maximum());
    // One more pass after the event loop processes geometry changes
    QTimer::singleShot(0, this, [this]() {
        if (!m_scroll) return;
        QScrollBar *b = m_scroll->verticalScrollBar();
        b->setValue(b->maximum());
    });
}

void MainWindow::showWelcome(bool show)
{
    if (m_welcome)
        m_welcome->setVisible(show);
}

void MainWindow::setGenerating(bool generating)
{
    m_generating = generating;
    m_sendBtn->setProperty("stopMode", generating);
    m_sendBtn->setText(generating ? QStringLiteral("■") : QStringLiteral("➤"));
    m_sendBtn->style()->unpolish(m_sendBtn);
    m_sendBtn->style()->polish(m_sendBtn);
    m_modelCombo->setEnabled(!generating);
    m_refreshBtn->setEnabled(!generating);
    m_attachBtn->setEnabled(!generating);
}

void MainWindow::updateAttachmentUi()
{
    const bool has = !m_attachedName.isEmpty();
    m_attachChip->setVisible(has);
    if (has) {
        const qint64 bytes = m_attachedContent.toUtf8().size();
        QString sizeHint;
        if (bytes < 1024)
            sizeHint = QStringLiteral("%1 B").arg(bytes);
        else if (bytes < 1024 * 1024)
            sizeHint = QStringLiteral("%1 KB").arg(bytes / 1024.0, 0, 'f', 1);
        else
            sizeHint = QStringLiteral("%1 MB").arg(bytes / (1024.0 * 1024.0), 0, 'f', 2);
        m_attachLabel->setText(QStringLiteral("📎  %1  ·  %2").arg(m_attachedName, sizeHint));
        m_attachLabel->setToolTip(m_attachedPath);
    }
}

QString MainWindow::loadFileContent(const QString &path, QString *errorOut) const
{
    QFileInfo fi(path);
    const QString ext = fi.suffix().toLower();

    // ── Office / PDF formats ──────────────────────────────────────────────
    if (ext == QLatin1String("pdf"))
        return extractPdfText(path, errorOut);

    if (ext == QLatin1String("docx"))
        return extractDocxText(path, errorOut);

    if (ext == QLatin1String("xlsx") || ext == QLatin1String("xlsm"))
        return extractXlsxText(path, errorOut);

    // Legacy binary Office – try common CLI tools when available
    if (ext == QLatin1String("doc")) {
        QString t = extractWithExternalTool(QStringLiteral("catdoc"),
                                            {QStringLiteral("-w"), path}, path, errorOut);
        if (!t.isEmpty()) return t;
        // fallback: LibreOffice headless → text
        return extractWithExternalTool(QStringLiteral("libreoffice"),
            {QStringLiteral("--headless"), QStringLiteral("--cat"), path}, path, errorOut);
    }
    if (ext == QLatin1String("xls")) {
        QString t = extractWithExternalTool(QStringLiteral("xls2csv"), {path}, path, errorOut);
        if (!t.isEmpty()) return t;
        return extractWithExternalTool(QStringLiteral("ssconvert"),
            {path, QStringLiteral("fd://1")}, path, errorOut);
    }
    if (ext == QLatin1String("odt") || ext == QLatin1String("ods") || ext == QLatin1String("odp")) {
        return extractWithExternalTool(QStringLiteral("libreoffice"),
            {QStringLiteral("--headless"), QStringLiteral("--cat"), path}, path, errorOut);
    }

    // ── Plain text / source code ──────────────────────────────────────────
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (errorOut)
            *errorOut = QStringLiteral("CANNOT OPEN FILE: %1").arg(f.errorString());
        return {};
    }

    const qint64 maxBytes = 512 * 1024; // 512 KB safety limit
    const QByteArray raw = f.read(maxBytes + 1);
    f.close();

    if (raw.isEmpty()) {
        if (errorOut)
            *errorOut = QStringLiteral("FILE IS EMPTY.");
        return {};
    }

    const bool truncated = raw.size() > maxBytes;
    QByteArray data = truncated ? raw.left(maxBytes) : raw;

    // Detect binary for unknown extensions
    int nulls = 0, control = 0;
    const int sample = qMin(data.size(), 4096);
    for (int i = 0; i < sample; ++i) {
        const unsigned char c = static_cast<unsigned char>(data.at(i));
        if (c == 0) ++nulls;
        else if (c < 9 || (c > 13 && c < 32)) ++control;
    }
    const bool looksBinary = (nulls > 2) || (control > sample / 8);

    static const QStringList textExts = {
        QStringLiteral("txt"), QStringLiteral("md"), QStringLiteral("markdown"),
        QStringLiteral("csv"), QStringLiteral("tsv"), QStringLiteral("log"),
        QStringLiteral("json"), QStringLiteral("xml"), QStringLiteral("yaml"),
        QStringLiteral("yml"), QStringLiteral("toml"), QStringLiteral("ini"),
        QStringLiteral("cfg"), QStringLiteral("conf"), QStringLiteral("rtf"),
        QStringLiteral("c"), QStringLiteral("h"), QStringLiteral("cpp"), QStringLiteral("cc"),
        QStringLiteral("cxx"), QStringLiteral("hpp"), QStringLiteral("hh"), QStringLiteral("hxx"),
        QStringLiteral("cs"), QStringLiteral("java"), QStringLiteral("kt"), QStringLiteral("kts"),
        QStringLiteral("py"), QStringLiteral("pyw"), QStringLiteral("rb"), QStringLiteral("go"),
        QStringLiteral("rs"), QStringLiteral("swift"), QStringLiteral("m"), QStringLiteral("mm"),
        QStringLiteral("js"), QStringLiteral("jsx"), QStringLiteral("ts"), QStringLiteral("tsx"),
        QStringLiteral("vue"), QStringLiteral("svelte"), QStringLiteral("php"), QStringLiteral("pl"),
        QStringLiteral("pm"), QStringLiteral("lua"), QStringLiteral("r"), QStringLiteral("scala"),
        QStringLiteral("dart"), QStringLiteral("sql"), QStringLiteral("sh"), QStringLiteral("bash"),
        QStringLiteral("zsh"), QStringLiteral("bat"), QStringLiteral("cmd"), QStringLiteral("ps1"),
        QStringLiteral("cmake"), QStringLiteral("make"), QStringLiteral("makefile"),
        QStringLiteral("gradle"), QStringLiteral("groovy"), QStringLiteral("qml"),
        QStringLiteral("html"), QStringLiteral("htm"), QStringLiteral("css"), QStringLiteral("scss"),
        QStringLiteral("less"), QStringLiteral("sass"), QStringLiteral("svg"),
        QStringLiteral("vb"), QStringLiteral("fs"), QStringLiteral("fsx"), QStringLiteral("f90"),
        QStringLiteral("f95"), QStringLiteral("asm"), QStringLiteral("s"),
        QStringLiteral("dockerfile"), QStringLiteral("gitignore"), QStringLiteral("env")
    };

    if (looksBinary && !textExts.contains(ext)) {
        if (errorOut)
            *errorOut = QStringLiteral(
                "UNSUPPORTED BINARY FORMAT.\n"
                "Supported: TXT, code, PDF, DOCX, XLSX, and (if tools installed) DOC/XLS/ODT.");
        return {};
    }

    QString text = QString::fromUtf8(data);
    if (text.contains(QChar::ReplacementCharacter))
        text = QString::fromLatin1(data);

    if (truncated)
        text += QStringLiteral("\n\n[… truncated to 512 KB …]");

    return text;
}

QString MainWindow::extractWithExternalTool(const QString &program, const QStringList &args,
                                            const QString &path, QString *errorOut) const
{
    Q_UNUSED(path);
    if (QStandardPaths::findExecutable(program).isEmpty()) {
        if (errorOut)
            *errorOut = QStringLiteral("TOOL NOT FOUND: %1  (install it to read this format)").arg(program);
        return {};
    }
    QProcess proc;
    // Keep stdout and stderr separate so error text is not mixed into content
    proc.setProcessChannelMode(QProcess::SeparateChannels);
    proc.start(program, args);
    if (!proc.waitForStarted(3000) || !proc.waitForFinished(20000)) {
        if (errorOut)
            *errorOut = QStringLiteral("FAILED TO RUN %1").arg(program);
        proc.kill();
        return {};
    }
    const QByteArray stdoutData = proc.readAllStandardOutput();
    const QByteArray stderrData = proc.readAllStandardError();
    if (proc.exitCode() != 0 && stdoutData.isEmpty()) {
        if (errorOut) {
            QString err = QStringLiteral("%1 EXITED WITH CODE %2").arg(program).arg(proc.exitCode());
            if (!stderrData.isEmpty())
                err += QStringLiteral(": ") + QString::fromUtf8(stderrData).left(200);
            *errorOut = err;
        }
        return {};
    }
    QString text = QString::fromUtf8(stdoutData);
    if (text.trimmed().isEmpty()) {
        if (errorOut)
            *errorOut = QStringLiteral("NO TEXT EXTRACTED BY %1").arg(program);
        return {};
    }
    if (text.size() > 512 * 1024)
        text = text.left(512 * 1024) + QStringLiteral("\n\n[… truncated to 512 KB …]");
    return text;
}

QString MainWindow::extractPdfText(const QString &path, QString *errorOut) const
{
    // Prefer pdftotext (poppler-utils)
    QString text = extractWithExternalTool(
        QStringLiteral("pdftotext"),
        {QStringLiteral("-layout"), QStringLiteral("-nopgbrk"), QStringLiteral("-q"), path, QStringLiteral("-")},
        path, errorOut);
    if (!text.isEmpty())
        return text;

    if (errorOut && errorOut->contains(QLatin1String("TOOL NOT FOUND"))) {
        *errorOut = QStringLiteral(
            "PDF SUPPORT REQUIRES poppler-utils.\n"
            "Install:  sudo apt install poppler-utils   OR   sudo dnf install poppler-utils");
    }
    return {};
}

QString MainWindow::stripXmlToText(const QString &xml)
{
    // Fast path: pull text nodes with QXmlStreamReader
    QString out;
    QXmlStreamReader reader(xml);
    while (!reader.atEnd()) {
        reader.readNext();
        if (reader.isCharacters() && !reader.isWhitespace()) {
            out += reader.text();
            out += QLatin1Char(' ');
        } else if (reader.isStartElement()) {
            const QString name = reader.name().toString();
            // Paragraph / row breaks for readability
            if (name == QLatin1String("p") || name == QLatin1String("br")
                || name == QLatin1String("tr") || name == QLatin1String("row"))
                out += QLatin1Char('\n');
        }
    }
    // Collapse excessive whitespace
    out.replace(QRegularExpression(QStringLiteral("[ \\t]+")), QStringLiteral(" "));
    out.replace(QRegularExpression(QStringLiteral("\\n{3,}")), QStringLiteral("\n\n"));
    return out.trimmed();
}

QString MainWindow::extractDocxText(const QString &path, QString *errorOut) const
{
    // DOCX = ZIP containing word/document.xml
    QProcess proc;
    proc.start(QStringLiteral("unzip"),
               {QStringLiteral("-p"), path, QStringLiteral("word/document.xml")});
    if (!proc.waitForFinished(15000) || proc.exitCode() != 0) {
        if (errorOut)
            *errorOut = QStringLiteral("CANNOT READ DOCX (is 'unzip' installed?)");
        return {};
    }
    const QString xml = QString::fromUtf8(proc.readAllStandardOutput());
    if (xml.isEmpty()) {
        if (errorOut)
            *errorOut = QStringLiteral("EMPTY document.xml INSIDE DOCX");
        return {};
    }
    QString text = stripXmlToText(xml);
    if (text.isEmpty()) {
        if (errorOut)
            *errorOut = QStringLiteral("NO TEXT FOUND IN DOCX");
        return {};
    }
    if (text.size() > 512 * 1024)
        text = text.left(512 * 1024) + QStringLiteral("\n\n[… truncated to 512 KB …]");
    return text;
}

QString MainWindow::extractXlsxText(const QString &path, QString *errorOut) const
{
    // XLSX is a ZIP package. Resolve sheet paths via workbook relationships
    // instead of assuming sheet1.xml … sheet5.xml.
    auto unzipEntry = [&](const QString &entry) -> QString {
        QProcess p;
        p.setProcessChannelMode(QProcess::SeparateChannels);
        p.start(QStringLiteral("unzip"), {QStringLiteral("-p"), path, entry});
        if (!p.waitForFinished(15000) || p.exitCode() != 0)
            return {};
        return QString::fromUtf8(p.readAllStandardOutput());
    };

    // --- Shared strings ---
    QStringList shared;
    {
        const QString ssXml = unzipEntry(QStringLiteral("xl/sharedStrings.xml"));
        if (!ssXml.isEmpty()) {
            QXmlStreamReader reader(ssXml);
            QString current;
            while (!reader.atEnd()) {
                reader.readNext();
                if (reader.isStartElement() && reader.name() == QLatin1String("si"))
                    current.clear();
                else if (reader.isCharacters())
                    current += reader.text();
                else if (reader.isEndElement() && reader.name() == QLatin1String("si"))
                    shared.append(current.trimmed());
            }
        }
    }

    // --- Resolve sheet list from workbook.xml + relationships ---
    struct SheetInfo { QString name; QString path; };
    QList<SheetInfo> sheets;

    const QString wbXml = unzipEntry(QStringLiteral("xl/workbook.xml"));
    const QString relsXml = unzipEntry(QStringLiteral("xl/_rels/workbook.xml.rels"));

    QHash<QString, QString> relIdToTarget;
    if (!relsXml.isEmpty()) {
        QXmlStreamReader rr(relsXml);
        while (!rr.atEnd()) {
            rr.readNext();
            if (rr.isStartElement() && rr.name() == QLatin1String("Relationship")) {
                const QString id = rr.attributes().value(QStringLiteral("Id")).toString();
                QString target = rr.attributes().value(QStringLiteral("Target")).toString();
                if (!id.isEmpty() && !target.isEmpty()) {
                    if (target.startsWith(QLatin1Char('/')))
                        target = target.mid(1);
                    else if (!target.startsWith(QLatin1String("xl/")))
                        target = QStringLiteral("xl/") + target;
                    relIdToTarget.insert(id, target);
                }
            }
        }
    }

    if (!wbXml.isEmpty()) {
        QXmlStreamReader wr(wbXml);
        while (!wr.atEnd()) {
            wr.readNext();
            if (wr.isStartElement() && wr.name() == QLatin1String("sheet")) {
                const QString name = wr.attributes().value(QStringLiteral("name")).toString();
                const QString rid = wr.attributes().value(QStringLiteral("r:id")).toString();
                QString sheetPath = relIdToTarget.value(rid);
                if (sheetPath.isEmpty()) {
                    // Fallback naming
                    const QString sheetId = wr.attributes().value(QStringLiteral("sheetId")).toString();
                    sheetPath = QStringLiteral("xl/worksheets/sheet%1.xml").arg(sheetId.isEmpty() ? QStringLiteral("1") : sheetId);
                }
                sheets.append({name.isEmpty() ? sheetPath : name, sheetPath});
            }
        }
    }

    // Fallback: probe sheet1…sheet20 if workbook parsing failed
    if (sheets.isEmpty()) {
        for (int s = 1; s <= 20; ++s) {
            const QString sp = QStringLiteral("xl/worksheets/sheet%1.xml").arg(s);
            if (!unzipEntry(sp).isEmpty())
                sheets.append({QStringLiteral("Sheet %1").arg(s), sp});
            else if (s > 5)
                break;
        }
    }

    // Helper: column letters -> 0-based index (A=0, Z=25, AA=26, …)
    auto colIndex = [](const QString &ref) -> int {
        int col = 0;
        for (QChar c : ref) {
            if (!c.isLetter())
                break;
            col = col * 26 + (c.toUpper().unicode() - 'A' + 1);
        }
        return col > 0 ? col - 1 : 0;
    };

    QStringList rows;
    for (int si = 0; si < sheets.size(); ++si) {
        const SheetInfo &info = sheets.at(si);
        const QString sheetXml = unzipEntry(info.path);
        if (sheetXml.isEmpty())
            continue;

        if (si > 0 || sheets.size() > 1)
            rows.append(QStringLiteral("\n── %1 ──").arg(info.name));

        QXmlStreamReader reader(sheetXml);
        QMap<int, QString> currentRow; // col -> value, preserves sparse layout
        int maxCol = -1;

        auto flushRow = [&]() {
            if (currentRow.isEmpty())
                return;
            QStringList cells;
            for (int c = 0; c <= maxCol; ++c)
                cells.append(currentRow.value(c));
            rows.append(cells.join(QLatin1Char('\t')));
            currentRow.clear();
            maxCol = -1;
        };

        while (!reader.atEnd()) {
            reader.readNext();
            if (reader.isStartElement() && reader.name() == QLatin1String("row")) {
                flushRow();
            } else if (reader.isStartElement() && reader.name() == QLatin1String("c")) {
                const QString t = reader.attributes().value(QStringLiteral("t")).toString();
                const QString r = reader.attributes().value(QStringLiteral("r")).toString(); // e.g. "C12"
                const int col = colIndex(r);

                QString cellVal;
                bool hasInline = false;

                // Walk children of <c>
                while (!(reader.isEndElement() && reader.name() == QLatin1String("c"))) {
                    reader.readNext();
                    if (reader.atEnd())
                        break;
                    if (reader.isStartElement() && reader.name() == QLatin1String("v")) {
                        reader.readNext();
                        if (reader.isCharacters())
                            cellVal = reader.text().toString();
                    } else if (reader.isStartElement() && reader.name() == QLatin1String("is")) {
                        // inlineStr
                        hasInline = true;
                        QString inlineText;
                        while (!(reader.isEndElement() && reader.name() == QLatin1String("is"))) {
                            reader.readNext();
                            if (reader.isCharacters())
                                inlineText += reader.text();
                            if (reader.atEnd())
                                break;
                        }
                        cellVal = inlineText.trimmed();
                    }
                }

                if (!hasInline && t == QLatin1String("s")) { // shared string index
                    bool ok = false;
                    int idx = cellVal.toInt(&ok);
                    if (ok && idx >= 0 && idx < shared.size())
                        cellVal = shared.at(idx);
                } else if (t == QLatin1String("b")) {
                    cellVal = (cellVal == QLatin1String("1")) ? QStringLiteral("TRUE")
                                                              : QStringLiteral("FALSE");
                } else if (t == QLatin1String("inlineStr") && !hasInline) {
                    // already handled via <is>
                }

                currentRow.insert(col, cellVal);
                if (col > maxCol)
                    maxCol = col;
            } else if (reader.isEndElement() && reader.name() == QLatin1String("row")) {
                flushRow();
            }
        }
        flushRow();
    }

    QString text = rows.join(QLatin1Char('\n'));
    if (text.trimmed().isEmpty()) {
        // Fallback: libreoffice / ssconvert
        text = extractWithExternalTool(QStringLiteral("ssconvert"),
            {path, QStringLiteral("fd://1")}, path, errorOut);
        if (text.isEmpty())
            text = extractWithExternalTool(QStringLiteral("libreoffice"),
                {QStringLiteral("--headless"), QStringLiteral("--cat"), path}, path, errorOut);
    }
    if (text.trimmed().isEmpty()) {
        if (errorOut)
            *errorOut = QStringLiteral("NO TEXT EXTRACTED FROM XLSX");
        return {};
    }
    if (text.size() > 512 * 1024)
        text = text.left(512 * 1024) + QStringLiteral("\n\n[… truncated to 512 KB …]");
    return text;
}

void MainWindow::onAttachFile()
{
    if (m_generating)
        return;

    const QString filter = QStringLiteral(
        "SUPPORTED FILES ("
        "*.txt *.md *.markdown *.log *.csv *.tsv "
        "*.json *.xml *.yaml *.yml *.toml *.ini *.cfg *.conf "
        "*.pdf *.docx *.xlsx *.xlsm *.doc *.xls *.odt *.ods "
        "*.c *.h *.cpp *.cc *.cxx *.hpp *.hh *.hxx "
        "*.cs *.java *.kt *.kts *.py *.pyw *.rb *.go *.rs *.swift "
        "*.js *.jsx *.ts *.tsx *.vue *.svelte *.php *.pl *.pm *.lua "
        "*.r *.scala *.dart *.sql *.sh *.bash *.zsh *.bat *.cmd *.ps1 "
        "*.cmake *.make *.makefile *.gradle *.groovy *.qml "
        "*.html *.htm *.css *.scss *.less *.sass *.svg "
        "*.vb *.fs *.fsx *.f90 *.f95 *.asm *.s "
        "*.dockerfile *.gitignore *.env"
        ");;"
        "Documents (*.pdf *.docx *.doc *.odt);;"
        "Spreadsheets (*.xlsx *.xlsm *.xls *.ods *.csv *.tsv);;"
        "Code (*.c *.cpp *.h *.py *.js *.ts *.java *.go *.rs *.sh);;"
        "ALL FILES (*)");

    const QString path = QFileDialog::getOpenFileName(
        this,
        QStringLiteral("ATTACH FILE (TEXT / CODE / PDF / DOCX / XLSX)"),
        QString(),
        filter);

    if (path.isEmpty())
        return;

    QString err;
    const QString content = loadFileContent(path, &err);
    if (content.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("CANNOT ATTACH"),
                             err.isEmpty() ? QStringLiteral("UNABLE TO READ FILE.") : err);
        return;
    }

    if (!err.isEmpty()) {
        // Soft warning (e.g. limited PDF extract) but still attach what we got
        QMessageBox::information(this, QStringLiteral("ATTACHMENT NOTE"), err);
    }

    m_attachedPath = path;
    m_attachedName = QFileInfo(path).fileName();
    m_attachedContent = content;
    updateAttachmentUi();
    m_input->setFocus();
}

void MainWindow::onRemoveAttachment()
{
    m_attachedPath.clear();
    m_attachedName.clear();
    m_attachedContent.clear();
    updateAttachmentUi();
}

void MainWindow::onSendClicked()
{
    if (m_generating) {
        onStopGeneration();
        return;
    }

    QString text = m_input->toPlainText().trimmed();
    const bool hasAttach = !m_attachedContent.isEmpty();

    if (text.isEmpty() && !hasAttach)
        return;

    if (m_currentModel.isEmpty() || m_currentModel == QStringLiteral("LOADING...")
        || m_currentModel == QStringLiteral("NO MODELS")) {
        QMessageBox::warning(this, QStringLiteral("NO MODEL"),
                             QStringLiteral("NO OLLAMA MODEL SELECTED.\n"
                                            "START OLLAMA AND CLICK THE REFRESH BUTTON."));
        return;
    }

    // Build the message that goes into history / is shown
    QString displayText = text;
    QString payloadText = text;

    if (hasAttach) {
        const QString block = QStringLiteral(
            "\n\n----- ATTACHED FILE: %1 -----\n%2\n----- END OF FILE -----\n")
                                  .arg(m_attachedName, m_attachedContent);
        payloadText = text.isEmpty()
                          ? QStringLiteral("PLEASE REVIEW THE ATTACHED FILE.") + block
                          : text + block;

        if (displayText.isEmpty())
            displayText = QStringLiteral("📎 %1").arg(m_attachedName);
        else
            displayText = QStringLiteral("📎 %1\n\n%2").arg(m_attachedName, text);
    }

    addMessage(ChatMessage::User, displayText);
    // Preserve full payload (including attachment text) for future turns
    if (!m_messages.isEmpty()) {
        ChatMessage *userMsg = m_messages.last();
        if (userMsg && userMsg->role() == ChatMessage::User && hasAttach)
            userMsg->setApiContent(payloadText);
    }
    m_input->clear();
    m_input->setFixedHeight(44);

    // Clear attachment after using it (one-shot)
    onRemoveAttachment();

    // Start assistant bubble
    addMessage(ChatMessage::Assistant, QString());
    setGenerating(true);

    QJsonArray history = buildMessageHistory();
    m_client->chat(m_currentModel, history, true);
}

QJsonArray MainWindow::buildMessageHistory() const
{
    // Soft context budget: keep newest messages whose combined content
    // stays under ~120k characters (~30k tokens rough estimate).
    static const int kMaxChars = 120000;

    QList<QJsonObject> ordered;
    for (ChatMessage *msg : m_messages) {
        // Skip empty assistant bubbles still streaming
        if (msg->role() == ChatMessage::Assistant && msg->text().isEmpty()
            && msg == m_currentAssistant)
            continue;

        QString role;
        switch (msg->role()) {
        case ChatMessage::User:
            role = QStringLiteral("user");
            break;
        case ChatMessage::System:
            role = QStringLiteral("system");
            break;
        default:
            role = QStringLiteral("assistant");
            break;
        }

        QJsonObject o;
        o.insert(QStringLiteral("role"), role);
        // Prefer API content (full attachment text) over display text
        o.insert(QStringLiteral("content"), msg->apiContent());
        ordered.append(o);
    }

    // Trim from the front while over budget, always keep the latest user turn
    int total = 0;
    for (const QJsonObject &o : ordered)
        total += o.value(QStringLiteral("content")).toString().size();

    int start = 0;
    while (total > kMaxChars && start < ordered.size() - 2) {
        total -= ordered.at(start).value(QStringLiteral("content")).toString().size();
        ++start;
    }

    QJsonArray arr;
    for (int i = start; i < ordered.size(); ++i)
        arr.append(ordered.at(i));
    return arr;
}

void MainWindow::onNewChat()
{
    if (m_generating)
        m_client->stop();

    for (ChatMessage *m : m_messages)
        m->deleteLater();
    m_messages.clear();
    m_currentAssistant = nullptr;

    // Clear layout except welcome
    while (m_messagesLayout->count() > 0) {
        QLayoutItem *item = m_messagesLayout->takeAt(0);
        if (item->widget() && item->widget() != m_welcome)
            item->widget()->deleteLater();
        delete item;
    }
    m_messagesLayout->addWidget(m_welcome);
    m_messagesLayout->addStretch();
    showWelcome(true);
    setGenerating(false);
    onRemoveAttachment();
    m_input->setFocus();
}

void MainWindow::onClearChat()
{
    onNewChat();
}

void MainWindow::onStopGeneration()
{
    m_client->stop();
    if (m_currentAssistant) {
        if (m_currentAssistant->text().isEmpty())
            m_currentAssistant->setText(QStringLiteral("[STOPPED]"));
        else
            m_currentAssistant->finalize();
    }
    setGenerating(false);
    m_currentAssistant = nullptr;
    scrollToBottom();
}

void MainWindow::onModelsReady(const QStringList &models)
{
    m_modelCombo->blockSignals(true);
    m_modelCombo->clear();

    if (models.isEmpty()) {
        m_modelCombo->addItem(QStringLiteral("NO MODELS"));
        m_currentModel.clear();
        m_modelCombo->setToolTip(QStringLiteral("NO MODELS INSTALLED"));
    } else {
        m_modelCombo->addItems(models);
        // Prefer previously selected or first model
        int idx = 0;
        if (!m_currentModel.isEmpty()) {
            int found = models.indexOf(m_currentModel);
            if (found >= 0)
                idx = found;
        }
        m_modelCombo->setCurrentIndex(idx);
        m_currentModel = m_modelCombo->itemText(idx);
        m_modelCombo->setToolTip(QStringLiteral("MODEL: %1\nCLICK TO CHANGE").arg(m_currentModel));
    }
    m_modelCombo->blockSignals(false);
    // Closed state always shows the short label
    if (QLineEdit *le = m_modelCombo->lineEdit())
        le->setText(models.isEmpty() ? QStringLiteral("NO MODELS")
                                     : QStringLiteral("MODEL"));
}

void MainWindow::onModelsFailed(const QString &error)
{
    m_modelCombo->blockSignals(true);
    m_modelCombo->clear();
    m_modelCombo->addItem(QStringLiteral("OFFLINE"));
    m_modelCombo->blockSignals(false);
    m_currentModel.clear();
    m_modelCombo->setToolTip(error.isEmpty()
        ? QStringLiteral("OLLAMA OFFLINE")
        : error);
    if (QLineEdit *le = m_modelCombo->lineEdit())
        le->setText(QStringLiteral("OFFLINE"));
}

void MainWindow::onStreamChunk(const QString &text)
{
    if (m_currentAssistant)
        m_currentAssistant->appendText(text);
    // Scroll is cheap; rebuild is throttled inside ChatMessage
    scrollToBottom();
}

void MainWindow::onStreamFinished()
{
    if (m_currentAssistant)
        m_currentAssistant->finalize();   // final full markdown render
    setGenerating(false);
    m_currentAssistant = nullptr;
    scrollToBottom();
    m_input->setFocus();
}

void MainWindow::onStreamCancelled()
{
    // User stopped generation: keep partial text, mark stream ended
    if (m_currentAssistant)
        m_currentAssistant->finalize();
    setGenerating(false);
    m_currentAssistant = nullptr;
    m_input->setFocus();
}

void MainWindow::onStreamError(const QString &error)
{
    if (m_currentAssistant) {
        if (m_currentAssistant->text().isEmpty())
            m_currentAssistant->setText(QStringLiteral("ERROR: ") + error);
        else {
            m_currentAssistant->appendText(QStringLiteral("\n\n[ERROR: ") + error + QStringLiteral("]"));
            m_currentAssistant->finalize();
        }
    }
    setGenerating(false);
    m_currentAssistant = nullptr;
    scrollToBottom();
}

void MainWindow::onConnectionStatus(bool online)
{
    m_statusDot->setProperty("online", online);
    m_statusDot->style()->unpolish(m_statusDot);
    m_statusDot->style()->polish(m_statusDot);
    m_statusDot->setToolTip(online ? QStringLiteral("OLLAMA ONLINE")
                                   : QStringLiteral("OLLAMA OFFLINE — START OLLAMA SERVE"));
}

void MainWindow::onModelChanged(int index)
{
    if (index < 0)
        return;
    const QString t = m_modelCombo->itemText(index);
    if (t != QStringLiteral("LOADING...") && t != QStringLiteral("NO MODELS")
        && t != QStringLiteral("OFFLINE")) {
        m_currentModel = t;
        m_modelCombo->setToolTip(QStringLiteral("MODEL: %1\nCLICK TO CHANGE").arg(m_currentModel));
    }
    // Keep closed-state label short
    if (QLineEdit *le = m_modelCombo->lineEdit()) {
        if (t == QStringLiteral("LOADING...") || t == QStringLiteral("NO MODELS")
            || t == QStringLiteral("OFFLINE"))
            le->setText(t);
        else
            le->setText(QStringLiteral("MODEL"));
    }
}

void MainWindow::refreshModels()
{
    m_modelCombo->blockSignals(true);
    m_modelCombo->clear();
    m_modelCombo->addItem(QStringLiteral("LOADING..."));
    m_modelCombo->blockSignals(false);
    if (QLineEdit *le = m_modelCombo->lineEdit())
        le->setText(QStringLiteral("MODEL"));
    m_modelCombo->setToolTip(QStringLiteral("LOADING MODELS…"));
    m_client->listModels();
}

void MainWindow::keyPressEvent(QKeyEvent *event)
{
    // Ctrl+Shift+N → new chat (still available)
    if (event->modifiers() == (Qt::ControlModifier | Qt::ShiftModifier)
        && event->key() == Qt::Key_N) {
        onNewChat();
        return;
    }
    // Ctrl+Shift+A → attach file
    if (event->modifiers() == (Qt::ControlModifier | Qt::ShiftModifier)
        && event->key() == Qt::Key_A) {
        onAttachFile();
        return;
    }
    // Ctrl+L → clear
    if (event->modifiers() == Qt::ControlModifier && event->key() == Qt::Key_L) {
        onClearChat();
        return;
    }
    // Esc → stop
    if (event->key() == Qt::Key_Escape && m_generating) {
        onStopGeneration();
        return;
    }

    // Enter is handled by eventFilter on m_input (QTextEdit eats the key otherwise)

    QMainWindow::keyPressEvent(event);
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    // QTextEdit consumes Return; intercept here for Enter-to-send
    if (watched == m_input && event->type() == QEvent::KeyPress) {
        auto *ke = static_cast<QKeyEvent *>(event);
        if ((ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter)
            && !(ke->modifiers() & Qt::ShiftModifier)) {
            if (!m_generating)
                onSendClicked();
            return true;   // consume — do not insert newline
        }
        // Shift+Enter falls through → newline
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (m_generating)
        m_client->stop();
    QMainWindow::closeEvent(event);
}
