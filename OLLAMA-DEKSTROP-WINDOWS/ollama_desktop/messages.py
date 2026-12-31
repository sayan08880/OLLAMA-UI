"""Chat bubbles, welcome screen and the Gmail result cards."""
import re
from email.utils import parsedate_to_datetime

from PySide6.QtCore import Qt, QTimer
from PySide6.QtWidgets import QFrame, QHBoxLayout, QLabel, QScrollArea, QVBoxLayout, QWidget

from hulk.email_text import strip_markdown

from . import theme
from .markdown import MarkdownView
from .widgets import TextView, copy_button, label


class Bubble(QWidget):
    """One message: avatar plus a column that holds text, forms or cards."""

    def __init__(self, role, parent=None):
        super().__init__(parent)
        self.role, self.dead = role, False
        row = QHBoxLayout(self)
        row.setContentsMargins(0, 0, 0, 14)
        row.setSpacing(12)
        avatar = QLabel("Y" if role == "user" else "AI")
        avatar.setObjectName("userAvatar" if role == "user" else "aiAvatar")
        avatar.setAlignment(Qt.AlignCenter)
        avatar.setFixedSize(32, 32)
        row.addWidget(avatar, 0, Qt.AlignTop)
        self.body = QFrame()
        self.body.setObjectName("userBubble" if role == "user" else "aiBubble")
        self.layout_ = QVBoxLayout(self.body)
        self.layout_.setContentsMargins(17, 12, 17, 12)
        row.addWidget(self.body, 1)
        self.view = self.status = self.dots = None

    def add(self, widget):
        self.layout_.addWidget(widget)
        return widget

    def clear(self):
        while self.layout_.count():
            item = self.layout_.takeAt(0)
            if item.widget():
                item.widget().hide()
                item.widget().deleteLater()
        if self.dots:
            self.dots[0].stop()
        self.view = self.status = self.dots = None

    def plain(self, text):
        self.clear()
        self.view = self.add(TextView())
        self.view.set_plain(text)

    def markdown(self, text):
        if not self.view:
            self.clear()
            self.view = self.add(MarkdownView())
        self.view.set_markdown(text)

    def wait(self, text=""):
        """Animated dots, optionally with a status line."""
        if not self.status:
            self.clear()
            self.status = self.add(label("", "muted"))
            timer = QTimer(self, interval=350)
            self.dots = [timer, 0, text]

            def tick():
                self.dots[1] = (self.dots[1] + 1) % 3
                if self.status:
                    self.status.setText("● " * (self.dots[1] + 1) + "  " + self.dots[2])
            timer.timeout.connect(tick)
            timer.start()
        self.dots[2] = text
        self.status.setText("●   " + text)

    def make_cards(self):
        self.clear()
        self.body.setObjectName("plainBubble")
        self.body.style().polish(self.body)
        self.layout_.setContentsMargins(0, 0, 0, 0)
        self.layout_.setSpacing(12)


class ChatView(QScrollArea):
    """Scrolling, centred message column that follows new text."""

    def __init__(self, parent=None):
        super().__init__(parent)
        self.setWidgetResizable(True)
        self.setFrameShape(QFrame.NoFrame)
        self.setHorizontalScrollBarPolicy(Qt.ScrollBarAlwaysOff)
        holder = QWidget()
        outer = QHBoxLayout(holder)
        outer.setContentsMargins(16, 20, 16, 8)
        column = QWidget()
        column.setMaximumWidth(800)
        self.column = QVBoxLayout(column)
        self.column.setContentsMargins(0, 0, 0, 0)
        self.column.setSpacing(0)
        self.column.addStretch()
        outer.addStretch()
        outer.addWidget(column, 100)
        outer.addStretch()
        self.setWidget(holder)
        self.viewport().setAutoFillBackground(False)
        holder.setAutoFillBackground(False)
        self.bubbles = []
        self.follow = True
        bar = self.verticalScrollBar()
        bar.valueChanged.connect(lambda v: setattr(self, "follow", v >= bar.maximum() - 40))
        bar.rangeChanged.connect(lambda _, high: self.follow and bar.setValue(high))

    def add(self, role):
        bubble = Bubble(role)
        self.column.insertWidget(self.column.count() - 1, bubble)
        self.bubbles.append(bubble)
        self.follow = True
        return bubble

    def clear(self):
        for bubble in self.bubbles:
            bubble.dead = True
            bubble.hide()
            bubble.deleteLater()
        self.bubbles.clear()


def welcome_screen():
    page = QWidget()
    layout = QVBoxLayout(page)
    layout.addStretch()
    badge = QLabel()
    badge.setPixmap(theme.pixmap("layers", theme.ACCENT, 40, 1.5))
    badge.setAlignment(Qt.AlignCenter)
    badge.setFixedSize(78, 78)
    badge.setStyleSheet("background: rgba(255,255,255,14); border: 1px solid rgba(255,255,255,36); border-radius: 24px;")
    layout.addWidget(badge, 0, Qt.AlignHCenter)
    title = label("WHAT CAN I HELP WITH?")
    title.setStyleSheet("font-size: 26px; font-weight: 700; color: #d7f7e9; margin-top: 14px;")
    hint = label("UPLOAD A FILE, START TYPING, OR TYPE /HELP", "muted")
    for widget in (title, hint):
        widget.setAlignment(Qt.AlignCenter)
        layout.addWidget(widget)
    layout.addStretch()
    return page


# ── Gmail result cards ──────────────────────────────────

SECTION = re.compile(r"(?:^|\n)\s*(?:\d+[.)]\s*)?\**\s*(SUMMARY|CATEGORY|IMPORTANT POINTS|ACTION REQUIRED|"
                     r"SUGGESTED REPLY)\s*\**\s*:?\**\s*", re.I)


def parse_analysis(text):
    marks = list(SECTION.finditer(text))
    return {m.group(1).upper(): text[m.end():marks[i + 1].start() if i + 1 < len(marks) else None].strip()
            for i, m in enumerate(marks)}


def parse_sender(value):
    match = re.match(r'^\s*"?([^"<]*?)"?\s*<([^>]+)>\s*$', str(value or ""))
    if match:
        return match.group(1).strip() or match.group(2), match.group(2)
    return value or "UNKNOWN", ""


def formal_date(value):
    """'Thu, 31 Dec 2026 08:04:30 GMT' -> '31 December 2026, 13:34' in local time."""
    try:
        when = parsedate_to_datetime(value)
        if when.tzinfo:
            when = when.astimezone()
        return f"{when.day} {when:%B %Y, %H:%M}"
    except (TypeError, ValueError, IndexError, OverflowError):
        return str(value or "")[:31]


def bullets(text):
    return [line for line in (re.sub(r"^\s*[-•*]\s*", "", raw).strip() for raw in text.split("\n")) if line]


def category_colour(value):
    for pattern, colour in ((r"work|job|career|business", "#93c5fd"), (r"personal|family|friend", "#6ee7b7"),
                            (r"promo|market|offer|sale", "#fcd34d"), (r"financ|bill|bank|invoice|pay", "#5eead4"),
                            (r"social|network", "#f9a8d4"), (r"spam|phish|scam|suspic", "#fca5a5")):
        if re.search(pattern, value, re.I):
            return colour
    return "#c4b5fd"


def _badge(text, colour):
    badge = label(text, wrap=False)
    badge.setStyleSheet(f"color: {colour}; border: 1px solid {colour}; border-radius: 10px;"
                        "padding: 3px 10px; font-size: 10px; font-weight: 700;")
    return badge


def _badges(*items):
    holder = QWidget()
    row = QHBoxLayout(holder)
    row.setContentsMargins(0, 4, 0, 0)
    for item in items:
        row.addWidget(item)
    row.addStretch()
    return holder


def _box(name, text):
    box = QFrame()
    box.setObjectName(name)
    layout = QVBoxLayout(box)
    layout.setContentsMargins(12, 9, 12, 9)
    view = TextView()
    view.set_plain(text)
    layout.addWidget(view)
    return box


def _heading(layout, title, copy=None):
    row = QHBoxLayout()
    row.setContentsMargins(0, 8, 0, 0)
    row.addWidget(label(title, "section", wrap=False))
    row.addStretch()
    if copy:
        row.addWidget(copy_button(copy))
    layout.addLayout(row)


def _card(name="mailCard"):
    card = QFrame()
    card.setObjectName(name)
    layout = QVBoxLayout(card)
    layout.setContentsMargins(18, 14, 16, 14)
    return card, layout


def _head(layout, email):
    name, address = parse_sender(email.get("from"))
    row = QHBoxLayout()
    avatar = label((name.strip() or "?")[0].upper(), wrap=False)
    avatar.setAlignment(Qt.AlignCenter)
    avatar.setFixedSize(38, 38)
    avatar.setStyleSheet("background: qlineargradient(x1:0,y1:0,x2:1,y2:1,stop:0 #ff6b5e,stop:1 #8b5cf6);"
                         "border-radius: 12px; font-weight: 700; font-size: 15px;")
    row.addWidget(avatar, 0, Qt.AlignTop)
    who = QVBoxLayout()
    who.addWidget(label(name, selectable=True))
    who.addWidget(label(address, "small", selectable=True))
    row.addLayout(who, 1)
    meta = QVBoxLayout()
    for text in (f"EMAIL {email.get('number', '')}", formal_date(email.get("date", ""))):
        item = label(text, "small", wrap=False)
        item.setAlignment(Qt.AlignRight)
        meta.addWidget(item)
    row.addLayout(meta)
    layout.addLayout(row)
    layout.addWidget(_box("mailBox", email.get("subject") or "(NO SUBJECT)"))


def _title(bubble, text):
    title = label(text, "gmailTitle")
    bubble.add(title)


def show_read(bubble, data):
    bubble.make_cards()
    count = data["count"]
    _title(bubble, f"●  INBOX · {count} LATEST EMAIL{'' if count == 1 else 'S'}")
    for email in data["emails"]:
        card, layout = _card()
        _head(layout, email)
        _heading(layout, "MESSAGE")
        layout.addWidget(_box("mailBox", email.get("body", "")))
        bubble.add(card)


def show_analysis(bubble, data):
    results, total = data["results"], data.get("total", len(data["results"]))
    bubble.make_cards()
    if results:
        _title(bubble, f"●  AI ANALYSIS · {len(results)} EMAIL{'' if len(results) == 1 else 'S'}")
    for email in results:
        card, layout = _card()
        _head(layout, email)
        summary = strip_markdown(email.get("summary", ""))
        parts = parse_analysis(summary)
        if not parts:
            layout.addWidget(_box("mailBox", summary))
        else:
            category = parts.get("CATEGORY", "").split("\n")[0].strip(" *")
            action = parts.get("ACTION REQUIRED", "")
            no_action = bool(re.search(r"no action|not need|not required|no need|none", action, re.I)) \
                and not re.search(r"should not follow", action, re.I)
            reply = re.sub(r"^\s*[-•*]\s*", "", parts.get("SUGGESTED REPLY", "")).strip()
            no_reply = not reply or re.match(r"(no action|no reply|none|n/a|there is no need)", reply, re.I)
            if category:
                layout.addWidget(_badges(
                    _badge(category.upper(), category_colour(category)),
                    _badge("✓ NO ACTION NEEDED" if no_action else "! ACTION NEEDED",
                           theme.ACCENT2 if no_action else "#fcd34d")))
            if parts.get("SUMMARY"):
                _heading(layout, "SUMMARY")
                layout.addWidget(label(parts["SUMMARY"], selectable=True))
            for key in ("IMPORTANT POINTS", "ACTION REQUIRED"):
                if parts.get(key) and not (key == "ACTION REQUIRED" and no_action):
                    _heading(layout, key)
                    for line in bullets(parts[key]):
                        layout.addWidget(_box("mailBox", "•  " + line))
            if not no_reply:
                _heading(layout, "SUGGESTED REPLY", copy=reply)
                layout.addWidget(_box("quote", reply))
        bubble.add(card)
    if len(results) < total:
        bubble.add(label(f"ANALYZING EMAIL {len(results) + 1} OF {total}...", "muted"))


def show_draft(bubble, data, recipient):
    bubble.make_cards()
    _title(bubble, "●  EMAIL DRAFT")
    saved = bool(data.get("saved") and data.get("draft_id"))
    card, layout = _card("draftCard")
    layout.addWidget(_badges(
        _badge("✓ SAVED TO GMAIL DRAFTS" if saved else "NOT SAVED — COPY MANUALLY",
               theme.ACCENT2 if saved else "#fcd34d"),
        _badge("NOT SENT", "#c4b5fd")))
    _heading(layout, "TO")
    layout.addWidget(_box("mailBox", recipient))
    _heading(layout, "SUBJECT", copy=data["subject"])
    layout.addWidget(_box("mailBox", data["subject"]))
    _heading(layout, "BODY", copy=data["body"])
    layout.addWidget(_box("quote", data["body"]))
    foot = QHBoxLayout()
    foot.addWidget(copy_button(f"SUBJECT: {data['subject']}\n\n{data['body']}", "COPY ALL"))
    foot.addStretch()
    if saved:
        foot.addWidget(label(f"DRAFT ID · {data['draft_id']}", "small", wrap=False))
    layout.addLayout(foot)
    bubble.add(card)
