"""The Gmail selection panel that takes the place of the input box."""
import re

from PySide6.QtCore import QRectF, QSize, Qt, QTimer, Signal
from PySide6.QtGui import QColor, QFont, QPainter, QPen
from PySide6.QtWidgets import (QAbstractButton, QButtonGroup, QFrame, QHBoxLayout, QLineEdit, QPlainTextEdit,
                               QPushButton, QScrollArea, QSizePolicy, QVBoxLayout, QWidget)

from . import theme
from .widgets import label

OPTIONS = [("connect", "CONNECT GMAIL KEY", "SIGN IN WITH GOOGLE OAUTH"),
           ("read", "MAIL READ", "LOAD YOUR LATEST EMAILS"),
           ("analyze", "ANALYZE MAILS", "AI SUMMARY OF EACH EMAIL"),
           ("draft", "GENERATE DRAFT", "WRITE AN EMAIL WITH AI"),
           ("save_draft", "SAVE DRAFT TO GMAIL", "GENERATE + SAVE (NEVER SENDS)")]


class OptionCard(QAbstractButton):
    """A radio option with dot, number, title and subtitle."""

    def __init__(self, number, title, subtitle):
        super().__init__()
        self.number, self.title, self.subtitle, self.compact = number, title, subtitle, False
        self.setCheckable(True)
        self.setCursor(Qt.PointingHandCursor)
        self.setAccessibleName(title)
        self.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Fixed)

    def set_compact(self, compact):
        self.compact = compact
        self.updateGeometry()

    def sizeHint(self):
        return QSize(300, 36 if self.compact else 50)

    def paintEvent(self, _):
        painter = QPainter(self)
        painter.setRenderHint(QPainter.Antialiasing)
        on, red = self.isChecked(), QColor(theme.GMAIL)
        area = QRectF(self.rect()).adjusted(1, 1, -1, -1)
        painter.setPen(QPen(red if on or self.hasFocus() else QColor(255, 255, 255, 24), 1))
        painter.setBrush(QColor(255, 90, 77, 40) if on else QColor(255, 255, 255, 30 if self.underMouse() else 10))
        painter.drawRoundedRect(area, 13, 13)
        mid = self.height() / 2
        painter.setPen(QPen(red if on else QColor(255, 255, 255, 80), 2))
        painter.setBrush(Qt.NoBrush)
        painter.drawEllipse(QRectF(14, mid - 9, 18, 18))
        painter.setPen(Qt.NoPen)
        if on:
            painter.setBrush(red)
            painter.drawEllipse(QRectF(18.5, mid - 4.5, 9, 9))
        painter.setBrush(red if on else QColor(255, 255, 255, 18))
        painter.drawRoundedRect(QRectF(42, mid - 11, 22, 22), 6, 6)
        font = QFont(self.font())
        font.setPixelSize(11)
        font.setBold(True)
        painter.setFont(font)
        painter.setPen(QColor(theme.TEXT))
        painter.drawText(QRectF(42, mid - 11, 22, 22), Qt.AlignCenter, str(self.number))
        font.setPixelSize(12)
        painter.setFont(font)
        width = self.width() - 86
        painter.drawText(QRectF(76, 0 if self.compact else 8, width, self.height() if self.compact else 18),
                         Qt.AlignVCenter, self.title)
        if not self.compact:
            font.setBold(False)
            font.setPixelSize(11)
            painter.setFont(font)
            painter.setPen(QColor(theme.TEXT3))
            painter.drawText(QRectF(76, 27, width, 16), Qt.AlignVCenter, self.subtitle)


class GmailPanel(QFrame):
    exit_requested = Signal()
    submitted = Signal(str, dict)  # action, values

    def __init__(self, parent=None):
        super().__init__(parent)
        self.setObjectName("gmailPanel")
        self.action, self.count, self.available = None, 5, 600
        outer = QVBoxLayout(self)
        outer.setContentsMargins(16, 12, 10, 12)

        head = QHBoxLayout()
        self.title = label("GMAIL MODE", "gmailTitle")
        head.addWidget(self.title, 1)
        leave = QPushButton("EXIT GMAIL")
        leave.setObjectName("copyButton")
        leave.clicked.connect(self.exit_requested)
        head.addWidget(leave)
        outer.addLayout(head)

        self.scroll = QScrollArea()
        self.scroll.setWidgetResizable(True)
        self.scroll.setHorizontalScrollBarPolicy(Qt.ScrollBarAlwaysOff)
        content = QWidget()
        self.content = QVBoxLayout(content)
        self.content.setContentsMargins(0, 4, 6, 0)
        self.group = QButtonGroup(self)
        self.cards = []
        for number, (key, title, subtitle) in enumerate(OPTIONS, 1):
            card = OptionCard(number, title, subtitle)
            card.clicked.connect(lambda _=False, k=key: self.choose(k))
            self.group.addButton(card)
            self.cards.append(card)
            self.content.addWidget(card)
        self.form = QWidget()
        self.form_layout = QVBoxLayout(self.form)
        self.form_layout.setContentsMargins(0, 8, 0, 0)
        self.form.hide()
        self.content.addWidget(self.form)
        self.content.addStretch()
        self.scroll.setWidget(content)
        content.setAutoFillBackground(False)
        outer.addWidget(self.scroll)
        self.submit = None
        self.busy = False

    def set_available(self, height):
        self.available = height
        self._resize()

    def _resize(self):
        wanted = self.content.sizeHint().height() + 6
        self.scroll.setFixedHeight(max(120, min(wanted, self.available - 70)))

    def reset(self):
        self.action = None
        self.group.setExclusive(False)
        for card in self.cards:
            card.setChecked(False)
            card.set_compact(False)
        self.group.setExclusive(True)
        self._empty_form()
        self.form.hide()
        QTimer.singleShot(0, self, self._resize)

    def _empty_form(self):
        self.submit = None
        while self.form_layout.count():
            item = self.form_layout.takeAt(0)
            if item.widget():
                item.widget().hide()
                item.widget().deleteLater()

    def choose(self, action):
        self.action = action
        self._empty_form()
        for card in self.cards:
            card.set_compact(True)
        add = self.form_layout.addWidget
        if action == "connect":
            add(label("THIS OPENS A GOOGLE SIGN-IN PAGE. FIRST TIME? EXIT GMAIL AND TYPE /GMAILHELP, "
                      "THEN /GMAILCONNECT.", "muted"))
            caption = "CONNECT GMAIL KEY"
        elif action in ("read", "analyze"):
            add(label("HOW MANY MAILS TO VIEW? (MAX 5)", "section"))
            row = QWidget()
            layout = QHBoxLayout(row)
            layout.setContentsMargins(0, 0, 0, 0)
            group = QButtonGroup(row)
            for n in range(1, 6):
                chip = QPushButton(str(n))
                chip.setObjectName("countChip")
                chip.setCheckable(True)
                chip.setChecked(n == self.count)
                chip.setFixedSize(38, 38)
                chip.clicked.connect(lambda _=False, v=n: setattr(self, "count", v))
                group.addButton(chip)
                layout.addWidget(chip)
            layout.addStretch()
            add(row)
            caption = "READ MAILS" if action == "read" else "ANALYZE MAILS"
        else:
            add(label("RECIPIENT EMAIL", "section"))
            self.to = QLineEdit()
            self.to.setPlaceholderText("EXAMPLE@GMAIL.COM")
            add(self.to)
            add(label("TOPIC / WHAT TO WRITE", "section"))
            self.topic = QPlainTextEdit()
            self.topic.setObjectName("field")
            self.topic.setPlaceholderText("WRITE ABOUT...")
            self.topic.setTabChangesFocus(True)
            self.topic.setFixedHeight(68)
            add(self.topic)
            caption = "GENERATE + SAVE DRAFT" if action == "save_draft" else "GENERATE DRAFT"
        self.warning = label("", "muted")
        self.warning.setStyleSheet(f"color: {theme.DANGER};")
        self.warning.hide()
        add(self.warning)
        self.submit = QPushButton(caption)
        self.submit.setObjectName("gmailSubmit")
        self.submit.setEnabled(not self.busy)
        self.submit.clicked.connect(self._submit)
        add(self.submit)
        self.form.show()

        def settle():
            self._resize()
            QTimer.singleShot(30, self.submit, lambda: self.scroll.ensureWidgetVisible(self.submit, 0, 6))
        QTimer.singleShot(30, self.submit, settle)

    def set_busy(self, busy):
        self.busy = busy
        if self.submit:
            self.submit.setEnabled(not busy)

    def _submit(self):
        values = {"count": self.count}
        if self.action in ("draft", "save_draft"):
            values = {"recipient": self.to.text().strip(), "topic": self.topic.toPlainText().strip()}
            if not values["topic"] or not re.fullmatch(r"[^@\s]+@[^@\s]+\.[^@\s]+", values["recipient"]):
                self.warning.setText("A VALID RECIPIENT EMAIL AND A TOPIC ARE REQUIRED")
                self.warning.show()
                return
            self.warning.hide()
        self.submitted.emit(self.action, values)
