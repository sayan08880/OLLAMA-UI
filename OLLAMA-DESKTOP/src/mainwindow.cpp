#include "mainwindow.h"

#include <QApplication>
#include <QKeyEvent>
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
    m_modelCombo->setMinimumWidth(180);
    m_modelCombo->setEditable(false);
    m_modelCombo->addItem(QStringLiteral("LOADING..."));
    connect(m_modelCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onModelChanged);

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
        "ATTACH FILE — TEXT AND PROGRAMMING SOURCE FILES (CTRL+SHIFT+A)"));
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
    m_input->setPlaceholderText(QStringLiteral("MESSAGE..."));
    m_input->setAcceptRichText(false);
    m_input->setFixedHeight(44);
    m_input->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_input->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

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
            border-radius: 20px;
            padding: 6px 14px;
            color: #aab0c4;
            min-height: 28px;
        }
        QComboBox#modelCombo:hover {
            background-color: rgba(255, 255, 255, 0.10);
            color: #f1f2f8;
        }
        QComboBox#modelCombo::drop-down {
            border: none;
            width: 24px;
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
    QScrollBar *bar = m_scroll->verticalScrollBar();
    bar->setValue(bar->maximum());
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
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (errorOut)
            *errorOut = QStringLiteral("CANNOT OPEN FILE: %1").arg(f.errorString());
        return {};
    }

    const qint64 maxBytes = 512 * 1024; // 512 KB safety limit for context
    const QByteArray raw = f.read(maxBytes + 1);
    f.close();

    if (raw.isEmpty()) {
        if (errorOut)
            *errorOut = QStringLiteral("FILE IS EMPTY.");
        return {};
    }

    const bool truncated = raw.size() > maxBytes;
    QByteArray data = truncated ? raw.left(maxBytes) : raw;

    // Detect binary: too many nulls or non-text bytes
    int nulls = 0;
    int control = 0;
    const int sample = qMin(data.size(), 4096);
    for (int i = 0; i < sample; ++i) {
        const unsigned char c = static_cast<unsigned char>(data.at(i));
        if (c == 0)
            ++nulls;
        else if (c < 9 || (c > 13 && c < 32))
            ++control;
    }
    const bool looksBinary = (nulls > 2) || (control > sample / 8);

    QFileInfo fi(path);
    const QString ext = fi.suffix().toLower();

    // Known text / code extensions — always try UTF-8
    static const QStringList textExts = {
        // docs / data
        QStringLiteral("txt"), QStringLiteral("md"), QStringLiteral("markdown"),
        QStringLiteral("csv"), QStringLiteral("tsv"), QStringLiteral("log"),
        QStringLiteral("json"), QStringLiteral("xml"), QStringLiteral("yaml"),
        QStringLiteral("yml"), QStringLiteral("toml"), QStringLiteral("ini"),
        QStringLiteral("cfg"), QStringLiteral("conf"), QStringLiteral("rtf"),
        // programming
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

    // ONLY TEXT AND PROGRAMMING SOURCE FILES ARE SUPPORTED (NO PDF/DOC/XLS)
    QString text;
    if (looksBinary && !textExts.contains(ext)) {
        if (errorOut)
            *errorOut = QStringLiteral(
                "ONLY TEXT AND PROGRAMMING FILES ARE SUPPORTED.\n"
                "PDF, DOC, DOCX, XLS, XLSX AND OTHER BINARY DOCUMENTS ARE NOT SUPPORTED.");
        return {};
    }

    // Decode as UTF-8 (with Latin-1 fallback for older encodings)
    text = QString::fromUtf8(data);
    if (text.contains(QChar::ReplacementCharacter)) {
        // fallback
        text = QString::fromLatin1(data);
    }

    if (truncated)
        text += QStringLiteral("\n\n[… truncated to 512 KB …]");

    return text;
}

void MainWindow::onAttachFile()
{
    if (m_generating)
        return;

    const QString filter = QStringLiteral(
        "TEXT AND CODE ("
        "*.txt *.md *.markdown *.log *.csv *.tsv "
        "*.json *.xml *.yaml *.yml *.toml *.ini *.cfg *.conf "
        "*.c *.h *.cpp *.cc *.cxx *.hpp *.hh *.hxx "
        "*.cs *.java *.kt *.kts *.py *.pyw *.rb *.go *.rs *.swift "
        "*.js *.jsx *.ts *.tsx *.vue *.svelte *.php *.pl *.pm *.lua "
        "*.r *.scala *.dart *.sql *.sh *.bash *.zsh *.bat *.cmd *.ps1 "
        "*.cmake *.make *.makefile *.gradle *.groovy *.qml "
        "*.html *.htm *.css *.scss *.less *.sass *.svg "
        "*.vb *.fs *.fsx *.f90 *.f95 *.asm *.s "
        "*.dockerfile *.gitignore *.env"
        ");;"
        "ALL FILES (*)");

    const QString path = QFileDialog::getOpenFileName(
        this,
        QStringLiteral("ATTACH TEXT OR PROGRAMMING FILE"),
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
    m_input->clear();
    m_input->setFixedHeight(44);

    // Clear attachment after using it (one-shot)
    onRemoveAttachment();

    // Start assistant bubble
    addMessage(ChatMessage::Assistant, QString());
    setGenerating(true);

    // Build history but replace the last user message content with the full payload
    // (so the model sees the file text; the bubble shows a shorter version)
    QJsonArray history = buildMessageHistory();
    if (!history.isEmpty()) {
        QJsonObject last = history.last().toObject();
        if (last.value(QStringLiteral("role")).toString() == QStringLiteral("user")) {
            last.insert(QStringLiteral("content"), payloadText);
            history.replace(history.size() - 1, last);
        }
    }

    m_client->chat(m_currentModel, history, true);
}

QJsonArray MainWindow::buildMessageHistory() const
{
    QJsonArray arr;
    for (ChatMessage *msg : m_messages) {
        // Skip empty assistant bubbles still streaming
        if (msg->role() == ChatMessage::Assistant && msg->text().isEmpty()
            && msg == m_currentAssistant)
            continue;

        QJsonObject o;
        o.insert(QStringLiteral("role"),
                 msg->role() == ChatMessage::User ? QStringLiteral("user")
                                                   : QStringLiteral("assistant"));
        o.insert(QStringLiteral("content"), msg->text());
        arr.append(o);
    }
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
    setGenerating(false);
    if (m_currentAssistant && m_currentAssistant->text().isEmpty())
        m_currentAssistant->setText(QStringLiteral("[STOPPED]"));
}

void MainWindow::onModelsReady(const QStringList &models)
{
    m_modelCombo->blockSignals(true);
    m_modelCombo->clear();

    if (models.isEmpty()) {
        m_modelCombo->addItem(QStringLiteral("NO MODELS"));
        m_currentModel.clear();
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
        m_currentModel = m_modelCombo->currentText();
    }
    m_modelCombo->blockSignals(false);
}

void MainWindow::onModelsFailed(const QString &error)
{
    m_modelCombo->blockSignals(true);
    m_modelCombo->clear();
    m_modelCombo->addItem(QStringLiteral("OFFLINE"));
    m_modelCombo->blockSignals(false);
    m_currentModel.clear();
    Q_UNUSED(error);
}

void MainWindow::onStreamChunk(const QString &text)
{
    if (m_currentAssistant)
        m_currentAssistant->appendText(text);
    scrollToBottom();
}

void MainWindow::onStreamFinished()
{
    setGenerating(false);
    m_currentAssistant = nullptr;
    m_input->setFocus();
}

void MainWindow::onStreamError(const QString &error)
{
    setGenerating(false);
    if (m_currentAssistant) {
        if (m_currentAssistant->text().isEmpty())
            m_currentAssistant->setText(QStringLiteral("ERROR: ") + error);
        else
            m_currentAssistant->appendText(QStringLiteral("\n\n[ERROR: ") + error + QStringLiteral("]"));
    }
    m_currentAssistant = nullptr;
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
        && t != QStringLiteral("OFFLINE"))
        m_currentModel = t;
}

void MainWindow::refreshModels()
{
    m_modelCombo->blockSignals(true);
    m_modelCombo->clear();
    m_modelCombo->addItem(QStringLiteral("LOADING..."));
    m_modelCombo->blockSignals(false);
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

    // Enter in input (without Shift) → send
    if (m_input->hasFocus() && event->key() == Qt::Key_Return
        && !(event->modifiers() & Qt::ShiftModifier)) {
        onSendClicked();
        return;
    }

    QMainWindow::keyPressEvent(event);
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (m_generating)
        m_client->stop();
    QMainWindow::closeEvent(event);
}
