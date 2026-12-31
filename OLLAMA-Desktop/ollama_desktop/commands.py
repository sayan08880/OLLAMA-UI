"""Chat commands: /help /webhelp /webconnect /gmailhelp /gmailconnect"""
import re
from pathlib import Path

from PySide6.QtWidgets import QFileDialog, QLineEdit, QPushButton

from . import gmail_tasks, settings, theme
from .widgets import TextView, label

HELP = """### Commands
- `/webhelp` how to get a free web search key
- `/webconnect` paste the key and connect
- `/gmailhelp` how to set up Gmail access
- `/gmailconnect` connect your Gmail account

**Keys:** Enter send · Shift+Enter new line · Esc stop · Ctrl+Shift+N new chat · Ctrl+L clear · Ctrl+O attach"""

WEBHELP = """### Get a free web search key (Tavily)
1. Open <https://app.tavily.com>
2. Sign up or log in. The free plan needs no credit card.
3. Copy the API key from the dashboard. It starts with `tvly-`.
4. Come back here, type `/webconnect` and paste it.
5. Click the globe button to turn web search on.

A normal search uses 1 credit. Keep the key private."""

GMAILHELP = """### Set up Gmail (one time, free)
1. Open <https://console.cloud.google.com/> and create or pick a project.
2. Enable the Gmail API: <https://console.cloud.google.com/apis/library/gmail.googleapis.com>
3. Open **Google Auth platform**. Click **Get started**, enter an app name and your email, and choose **External** audience.
4. Under **Audience**, add your own Gmail address as a **Test user**.
5. Under **Clients**, click **Create client**, choose **Desktop app**, and download the JSON file.
6. Type `/gmailconnect`, choose that file and click sign in.

While the app is in **Testing** status, Google ends the sign-in after 7 days. Just run `/gmailconnect` again."""


def _text(bubble, text):
    view = bubble.add(TextView())
    view.set_markdown(text)


def _result(box, ok, message):
    box.setStyleSheet(f"color: {theme.ACCENT2 if ok else theme.DANGER};")
    box.setText(message)


def web_connect(window, bubble):
    _text(bubble, "### Connect web search")
    field = bubble.add(QLineEdit())
    field.setEchoMode(QLineEdit.Password)
    field.setPlaceholderText("tvly-...")
    button = bubble.add(QPushButton("CONNECT"))
    box = bubble.add(label())
    _text(bubble, "The key is saved in `.env` on this computer. No restart needed.")

    def connect():
        key = field.text().strip()
        if not key or not button.isEnabled():
            return
        button.setEnabled(False)
        _result(box, True, "CHECKING KEY...")
        done = window.tracker.start("web key")

        def answer(event):
            if event["type"] != "result":
                return
            data = event["data"]
            done(data.get("ok", False))
            if bubble.dead:
                return
            button.setEnabled(True)
            _result(box, data.get("ok"), data.get("message", ""))
            if data.get("ok"):
                field.clear()
        window.engine.request("web_key", answer, key=key)

    button.clicked.connect(connect)
    field.returnPressed.connect(connect)


def gmail_connect(window, bubble):
    _text(bubble, "### Connect Gmail\nChoose the credentials JSON from `/gmailhelp`. Skip this if you added it before.")
    chooser = bubble.add(QPushButton("CHOOSE CREDENTIALS FILE..."))
    button = bubble.add(QPushButton("SIGN IN WITH GOOGLE"))
    box = bubble.add(label())
    chosen = []

    def choose():
        path, _ = QFileDialog.getOpenFileName(window, "Google credentials", str(Path.home()), "JSON files (*.json)")
        if path and not bubble.dead:
            chosen[:] = [path]
            chooser.setText(path.rsplit("/", 1)[-1])

    def connect():
        if chosen:
            done = window.tracker.start("gmail credentials")
            try:
                settings.save_gmail_credentials(chosen[0])
                done(True)
            except (OSError, ValueError) as error:
                done(False)
                return _result(box, False, str(error))
        button.setEnabled(False)
        _result(box, True, "FINISH SIGN-IN IN THE GOOGLE BROWSER PAGE (5 MINUTE LIMIT)...")
        done_connect = window.tracker.start("gmail connect")

        def answer(data):
            done_connect(data["ok"])
            if not bubble.dead:
                button.setEnabled(True)
                _result(box, data["ok"], data["message"])
            window.check_gmail()
        window.tasks.run(gmail_tasks.connect, answer)

    chooser.clicked.connect(choose)
    button.clicked.connect(connect)


STATIC = {"/help": HELP, "/webhelp": WEBHELP, "/gmailhelp": GMAILHELP}
FORMS = {"/webconnect": web_connect, "/gmailconnect": gmail_connect}


def run(window, text):
    """Returns True when the text was a command (so it is never sent to the model)."""
    if not re.match(r"/[a-z]+(\s|$)", text, re.I):
        return False
    name = text.split()[0].lower()
    if name not in STATIC and name not in FORMS and " " in text:
        return False  # e.g. a path-like question
    window.show_chat()
    window.chat.add("user").plain(name)  # never echo anything typed after it
    bubble = window.chat.add("ai")
    if name in FORMS:
        FORMS[name](window, bubble)
    else:
        _text(bubble, STATIC.get(name, f"Unknown command `{name}`. Type `/help`."))
    return True
