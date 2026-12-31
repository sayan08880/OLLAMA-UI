"""Main window of the OLLAMA desktop app."""
import signal
import sys
from pathlib import Path

from PySide6.QtCore import QSettings, QSize, Qt, QTimer
from PySide6.QtGui import QAction, QActionGroup, QIcon, QKeySequence, QPixmap, QShortcut
from PySide6.QtWidgets import (QApplication, QFileDialog, QFrame, QHBoxLayout, QLabel, QMainWindow, QMenu,
                               QMessageBox, QPushButton, QSizePolicy, QStackedWidget, QVBoxLayout, QWidget)

from . import commands, documents, gmail_tasks, settings, theme
from .backend import Engine, Tasks, Tracker
from .gmail_panel import GmailPanel
from .messages import ChatView, show_analysis, show_draft, show_read, welcome_screen
from .status import StatusDialog
from .widgets import Aurora, ChatInput, Chip, icon_button, label, repolish


class MainWindow(QMainWindow):
    def __init__(self):
        super().__init__()
        self.setWindowTitle("OLLAMA")
        self.setMinimumSize(640, 560)
        self.resize(1100, 760)
        self.setAcceptDrops(True)
        self.engine = Engine(self)
        self.tasks = Tasks(self)
        self.tracker = Tracker()

        self.generating = None      # (request id, bubble) while a reply streams
        self.reply = ""
        self.attached = None        # (name, document id)
        self.upload_ticket = 0
        self.model = None
        self.models = []
        self.gmail_busy = False
        self.gmail_cancel = False
        self.status_dialog = None

        root = Aurora()
        root.busy = lambda: self.generating is not None or self.gmail_busy
        self.setCentralWidget(root)
        layout = QVBoxLayout(root)
        layout.setContentsMargins(14, 12, 14, 12)
        layout.addWidget(self._top_bar())
        self.stack = QStackedWidget()
        self.stack.setMinimumHeight(0)
        welcome = welcome_screen()
        welcome.setSizePolicy(QSizePolicy.Preferred, QSizePolicy.Ignored)  # may shrink for the Gmail panel
        self.stack.addWidget(welcome)
        self.chat = ChatView()
        self.stack.addWidget(self.chat)
        layout.addWidget(self.stack, 1)
        layout.addStretch(0)  # takes the space when the welcome screen is hidden
        layout.addLayout(self._bottom())

        for keys, action in (("Ctrl+Shift+N", self.new_chat), ("Ctrl+L", self.new_chat), ("Esc", self.escape),
                             ("Ctrl+O", self.pick_file), ("Ctrl+Q", self.close)):
            QShortcut(QKeySequence(keys), self, activated=action)

        self.render_timer = QTimer(self, interval=70, singleShot=True, timeout=self._render)
        self.retry = QTimer(self, interval=5000, singleShot=True, timeout=self.load_models)
        self.store = QSettings(str(settings.HOME / "window.ini"), QSettings.IniFormat)
        if self.store.value("geometry"):
            self.restoreGeometry(self.store.value("geometry"))

        QTimer.singleShot(0, self, self.load_models)
        QTimer.singleShot(0, self, self.check_gmail)
        self.input.setFocus()

    # ── layout ──────────────────────────────────────────
    def _top_bar(self):
        bar = QFrame()
        bar.setObjectName("topbar")
        bar.setFixedHeight(60)
        row = QHBoxLayout(bar)
        row.setContentsMargins(16, 0, 12, 0)
        logo = QLabel()
        logo.setPixmap(theme.pixmap("layers", theme.ACCENT, 22))
        row.addWidget(logo)
        row.addWidget(label("OLLAMA", "logo", wrap=False))
        self.model_button = QPushButton("●  AI  ▾")
        self.model_button.setObjectName("modelPill")
        self.model_button.setCursor(Qt.PointingHandCursor)
        self.model_menu = QMenu(self)
        self.model_button.setMenu(self.model_menu)
        row.addSpacing(8)
        row.addWidget(self.model_button)
        row.addStretch()
        for name, tip, action in (("plus", "NEW CHAT (Ctrl+Shift+N)", self.new_chat),
                                  ("status", "STATUS", self.show_status),
                                  ("trash", "CLEAR CHAT (Ctrl+L)", self.new_chat)):
            button = icon_button(name, tip)
            button.clicked.connect(action)
            row.addWidget(button)
        return bar

    def _bottom(self):
        outer = QHBoxLayout()
        holder = QWidget()
        holder.setMaximumWidth(800)
        column = QVBoxLayout(holder)
        column.setContentsMargins(0, 0, 0, 0)
        outer.addStretch(1)
        outer.addWidget(holder, 100)
        outer.addStretch(1)

        self.gmail_panel = GmailPanel()
        self.gmail_panel.exit_requested.connect(lambda: self.set_gmail(False))
        self.gmail_panel.submitted.connect(self.gmail_submit)
        self.gmail_panel.hide()
        column.addWidget(self.gmail_panel)

        self.input_box = QFrame()
        self.input_box.setObjectName("inputBox")
        row = QHBoxLayout(self.input_box)
        row.setContentsMargins(10, 8, 10, 8)
        attach = icon_button("clip", "UPLOAD FILE (Ctrl+O)", theme.TEXT3)
        attach.clicked.connect(self.pick_file)
        self.web_button = icon_button("globe", "WEB SEARCH (TAVILY)", theme.TEXT3)
        self.web_button.setProperty("tone", "web")
        self.web_button.setCheckable(True)
        self.web_button.toggled.connect(self.set_web)
        self.gmail_button = icon_button("mail", "GMAIL INTEGRATION", theme.TEXT3)
        self.gmail_button.setProperty("tone", "gmail")
        self.gmail_button.setCheckable(True)
        self.gmail_button.clicked.connect(lambda: self.set_gmail(not self.gmail_panel.isVisible()))
        self.input = ChatInput()
        self.input.submitted.connect(self.send)
        self.input.focus_changed.connect(lambda on: repolish(self.input_box, focused=on))
        self.send_button = icon_button("send", "SEND", "#ffffff", 38)
        self.send_button.setObjectName("sendButton")
        self.send_button.clicked.connect(self.send_clicked)
        for widget in (attach, self.web_button, self.gmail_button):
            row.addWidget(widget, 0, Qt.AlignBottom)
        row.addWidget(self.input, 1)
        row.addWidget(self.send_button, 0, Qt.AlignBottom)
        column.addWidget(self.input_box)

        chips = QHBoxLayout()
        self.file_chip, self.web_chip, self.gmail_chip = Chip(), Chip(), Chip()
        self.file_chip.closed.connect(self.remove_file)
        self.web_chip.closed.connect(lambda: self.web_button.setChecked(False))
        self.gmail_chip.closed.connect(lambda: self.set_gmail(False))
        for chip in (self.file_chip, self.web_chip, self.gmail_chip):
            chips.addWidget(chip)
        chips.addStretch()
        column.addLayout(chips)
        return outer

    def resizeEvent(self, event):
        super().resizeEvent(event)
        self._size_gmail()

    def _size_gmail(self):
        # Keep room for results when a chat is showing
        height, chatting = self.height(), self.stack.currentIndex() == 1
        # In a short window the Gmail panel needs the welcome screen's place
        self.stack.setVisible(chatting or self.gmail_panel.isHidden() or height >= 860)
        self.gmail_panel.set_available(int(height * 0.64) if chatting else height - 140)

    def closeEvent(self, event):
        self.gmail_cancel = True
        self.store.setValue("geometry", self.saveGeometry())
        self.engine.stop()
        super().closeEvent(event)

    # ── models ──────────────────────────────────────────
    def load_models(self):
        done = self.tracker.start("models")

        def answer(event):
            if event["type"] != "result":
                return
            data = event["data"]
            done(bool(data.get("ok")))
            if not data.get("ok"):
                self.models = []
                self._model_pill("OFFLINE", theme.DANGER)
                self._model_menu()
                self.retry.start()
                return
            self.models = [m["name"] for m in data.get("models", [])]
            if self.model not in self.models:
                preferred = [m for m in self.models if m == data.get("default_model")] \
                    or [m for m in self.models if "qwen2.5" in m] or self.models
                self.model = preferred[0] if preferred else None
            self._model_pill(self.model or "NO MODELS", theme.ACCENT)
            self._model_menu()
            if self.model:
                self.warm(self.model)
            else:
                self.retry.start()
        self.engine.request("models", answer)

    def _model_pill(self, text, colour):
        self.model_button.setText(f"●  {text}  ▾")
        self.model_button.setStyleSheet(f"color: {colour};")

    def _model_menu(self):
        self.model_menu.clear()
        group = QActionGroup(self.model_menu)
        for name in self.models:
            action = QAction(name, group, checkable=True, checked=name == self.model)
            action.triggered.connect(lambda _=False, n=name: self.choose_model(n))
            self.model_menu.addAction(action)
        if not self.models:
            self.model_menu.addAction("NO MODELS FOUND").setEnabled(False)
        self.model_menu.addSeparator()
        self.model_menu.addAction("REFRESH LIST", self.load_models)

    def choose_model(self, name):
        self.model = name
        self._model_pill(name, theme.ACCENT)
        self._model_menu()
        self.warm(name)

    def warm(self, model):
        done = self.tracker.start("warm")
        self.engine.request("warm", lambda ev: ev["type"] == "result" and done(ev["data"].get("ok", False)),
                            model=model)

    # ── chat ────────────────────────────────────────────
    def show_chat(self):
        self.stack.setCurrentWidget(self.chat)
        self._size_gmail()

    def show_status(self):
        if not self.status_dialog:
            self.status_dialog = StatusDialog(self.engine, self.tracker, self)
        self.status_dialog.show()
        self.status_dialog.raise_()

    def new_chat(self):
        self.stop_generating(mark=False)
        self.gmail_cancel = True
        self.chat.clear()
        self.stack.setCurrentIndex(0)
        self._size_gmail()
        self.remove_file()
        self.input.clear()
        self.input.setFocus()

    def escape(self):
        if self.generating:
            self.stop_generating()
        elif self.gmail_busy:
            self.gmail_cancel = True
        elif self.gmail_panel.isVisible():
            self.set_gmail(False)

    def send_clicked(self):
        if self.generating:
            self.stop_generating()
        else:
            self.send()

    def send(self):
        if self.gmail_panel.isVisible():
            return
        text = self.input.toPlainText().strip()
        if commands.run(self, text):
            self.input.clear()
            return
        if (not text and not self.attached) or self.generating:
            return
        self.show_chat()
        name = self.attached[0] if self.attached else None
        shown = f"📎 {name}\n{text}".strip() if name else text
        self.chat.add("user").plain(shown)
        self.input.clear()
        bubble = self.chat.add("ai")
        bubble.wait()
        self.reply = ""
        done = self.tracker.start("chat")

        def event(ev):
            if bubble.dead:
                return
            if ev["type"] == "status" and not self.reply:
                bubble.wait(ev["text"])
            elif ev["type"] == "text":
                self.reply += ev["text"]
                if not self.render_timer.isActive():
                    self.render_timer.start()
            elif ev["type"] == "done":
                done("[ERROR:" not in self.reply)
                self._finish()

        self._set_sending(True)
        self.generating = (None, bubble)
        request_id = self.engine.request(
            "chat", event, message=text or f"ANALYZE THIS FILE: {name}", model=self.model,
            doc_id=self.attached[1] if self.attached else None, web_search=self.web_button.isChecked())
        if self.generating:  # may already have failed
            self.generating = (request_id, bubble)

    def _render(self):
        if self.generating and self.reply:
            self.generating[1].markdown(self.reply)

    def _finish(self, note=""):
        if not self.generating:
            return
        bubble = self.generating[1]
        self.generating = None
        self.render_timer.stop()
        answer = self.reply
        if answer or note:
            bubble.markdown(answer + note)
        else:
            bubble.markdown("_NO REPLY_")
        if answer:
            bubble.add_copy(answer)
        self._set_sending(False)

    def stop_generating(self, mark=True):
        if not self.generating:
            return
        if self.generating[0]:
            self.engine.cancel(self.generating[0])
        self._finish("\n\n_STOPPED_" if mark else "")

    def _set_sending(self, on):
        self.send_button.setIcon(theme.icon("stop" if on else "send", "#ffffff"))
        self.send_button.setToolTip("STOP GENERATING" if on else "SEND")
        repolish(self.send_button, stopping=on)

    # ── files ───────────────────────────────────────────
    def pick_file(self):
        if self.gmail_panel.isVisible():
            return
        path, _ = QFileDialog.getOpenFileName(self, "Attach a document", str(Path.home()))
        if path:
            self.attach(path)

    def dragEnterEvent(self, event):
        if any(url.isLocalFile() for url in event.mimeData().urls()):
            event.acceptProposedAction()

    def dropEvent(self, event):
        files = [url.toLocalFile() for url in event.mimeData().urls() if url.isLocalFile()]
        if files:
            event.acceptProposedAction()
            self.attach(files[0])

    def attach(self, path):
        self.upload_ticket += 1
        ticket = self.upload_ticket
        self.file_chip.show_text("INDEXING DOCUMENT...", closable=True)
        done = self.tracker.start("upload")

        def failed(message):
            done(False)
            if ticket == self.upload_ticket:
                self.remove_file()
                QMessageBox.warning(self, "OLLAMA", "UPLOAD FAILED: " + message)

        def extracted(result):
            if ticket != self.upload_ticket:
                return
            if isinstance(result, dict):
                return failed(result["message"])
            name, pages = result

            def indexed(event):
                if event["type"] != "result":
                    return
                data = event["data"]
                if not data.get("ok"):
                    return failed(data.get("message", "ERROR"))
                done(True)
                if ticket != self.upload_ticket:
                    return
                self.attached = (data["filename"], data["doc_id"])
                cut = " (TRUNCATED)" if data["truncated"] else ""
                self.file_chip.show_text(f"📎 {data['filename']} · {data['chunks']} SECTIONS{cut}")
                self._placeholder()
                self.input.setFocus()
            self.engine.request("index", indexed, name=name, pages=pages)

        self.tasks.run(lambda: documents.extract(path), extracted)

    def remove_file(self):
        self.upload_ticket += 1
        self.attached = None
        self.file_chip.hide()
        self._placeholder()

    def _placeholder(self):
        self.input.setPlaceholderText("ASK ABOUT THIS FILE..." if self.attached else
                                      "WEB CONNECTED (TAVILY)" if self.web_button.isChecked() else "MESSAGE...")

    def set_web(self, on):
        self.web_button.setIcon(theme.icon("globe", theme.ACCENT2 if on else theme.TEXT3))
        if on:
            self.web_chip.show_text("🌐 WEB SEARCH ON")
        else:
            self.web_chip.hide()
        self._placeholder()

    # ── gmail ───────────────────────────────────────────
    def set_gmail(self, on):
        self.gmail_button.setChecked(on)
        self.gmail_button.setIcon(theme.icon("mail", theme.GMAIL if on else theme.TEXT3))
        self.gmail_panel.reset()
        self.gmail_panel.setVisible(on)
        self.input_box.setVisible(not on)
        self._size_gmail()
        if on:
            self.web_button.setChecked(False)
            self.gmail_chip.show_text("GMAIL MODE ON")
            self.check_gmail()
        else:
            self.gmail_chip.hide()
            self.input.setFocus()

    def check_gmail(self):
        if not settings.token_file().exists():  # never signed in: nothing to ask Google
            self.gmail_panel.title.setText("●  GMAIL NOT CONNECTED — CLICK CONNECT GMAIL KEY")
            return
        done = self.tracker.start("gmail status")

        def answer(data):
            done(data.get("ok", False))
            self.gmail_panel.title.setText("●  " + (data.get("message") or "GMAIL NOT CONNECTED")[:160])
        self.tasks.run(gmail_tasks.status, answer)

    def gmail_submit(self, action, values):
        if self.gmail_busy:
            return
        self.show_chat()
        count = values.get("count")
        recipient = values.get("recipient")
        said = {"connect": "CONNECT GMAIL KEY", "read": f"MAIL READ {count} MAIL",
                "analyze": f"ANALYZE {count} MAILS", "draft": f"GENERATE DRAFT TO: {recipient}",
                "save_draft": f"GENERATE + SAVE DRAFT TO: {recipient}"}[action]
        self.chat.add("user").plain(said)
        bubble = self.chat.add("ai")
        bubble.wait("WORKING...")
        self.gmail_busy, self.gmail_cancel = True, False
        self.gmail_panel.set_busy(True)
        name = {"save_draft": "draft"}.get(action, action)
        done = self.tracker.start(f"gmail {name}")

        def finished(data):
            done(bool(data.get("ok")))
            self.gmail_busy = False
            self.gmail_panel.set_busy(False)
            if action == "connect":
                self.check_gmail()
            if bubble.dead:
                return
            if not data.get("ok") or action == "connect":
                bubble.plain(data.get("message", "ERROR"))
            elif action == "read":
                show_read(bubble, data)
            elif action == "analyze":
                show_analysis(bubble, data)
            else:
                show_draft(bubble, data, recipient)

        model = self.model
        if action == "connect":
            self.tasks.run(gmail_tasks.connect, finished)
        elif action == "read":
            self.tasks.run(lambda: gmail_tasks.read(count), finished)
        elif action == "analyze":
            self.tasks.run(lambda progress: gmail_tasks.analyze(count, model, progress, lambda: self.gmail_cancel),
                           finished, lambda data: bubble.dead or show_analysis(bubble, data))
        else:
            self.tasks.run(lambda: gmail_tasks.draft(recipient, values["topic"], action == "save_draft", model),
                           finished)


def main():
    settings.prepare()
    app = QApplication(sys.argv)
    app.setApplicationName("ollama-desktop")
    app.setApplicationDisplayName("OLLAMA")
    app.setDesktopFileName("ollama-desktop")  # links the window to its menu icon on Wayland
    app.setStyle("Fusion")
    app.setStyleSheet(theme.STYLE)
    app.setWindowIcon(QIcon(str(settings.ICON)))
    window = MainWindow()
    window.show()
    for sig in (signal.SIGINT, signal.SIGTERM):
        signal.signal(sig, lambda *_: window.close())
    pulse = QTimer(interval=300, timeout=lambda: None)  # lets Python see Ctrl+C
    pulse.start()
    return app.exec()
