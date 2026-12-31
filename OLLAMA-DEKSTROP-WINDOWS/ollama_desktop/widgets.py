"""Small reusable widgets: background, text view, input box, chips, spinner."""
import re

from PySide6.QtCore import QByteArray, QPointF, QSize, Qt, QTimer, QUrl, Signal
from PySide6.QtGui import (QColor, QDesktopServices, QFont, QGuiApplication, QPainter, QRadialGradient,
                           QTextCharFormat,                           QTextCursor, QTextDocument, QTextFormat, QTextOption)
from PySide6.QtWidgets import (QFrame, QHBoxLayout, QLabel, QPlainTextEdit, QPushButton, QSizePolicy,
                               QTextBrowser, QWidget)

from . import theme


class Aurora(QWidget):
    """Black background with slowly drifting violet, blue and green light."""

    ORBS = [("#6d28d9", .08, .08, .16, .14, 340, 115), ("#2563eb", .58, .50, -.12, .08, 270, 62),
            ("#059669", .96, .96, -.15, -.12, 370, 105)]

    def __init__(self, parent=None):
        super().__init__(parent)
        self.phase, self.step = 0.0, 0.004
        self.busy = lambda: False
        self.timer = QTimer(self, interval=80, timeout=self._tick)
        self.timer.start()

    def _tick(self):
        window = self.window()
        if not window.isActiveWindow() or window.isMinimized() or self.busy():
            return  # leave the CPU to the model
        self.phase += self.step
        if not 0 <= self.phase <= 1:
            self.step = -self.step
            self.phase = min(1.0, max(0.0, self.phase))
        self.update()

    def paintEvent(self, _):
        painter = QPainter(self)
        painter.fillRect(self.rect(), QColor(theme.BG))
        for color, x, y, dx, dy, radius, alpha in self.ORBS:
            centre = QPointF(self.width() * (x + dx * self.phase), self.height() * (y + dy * self.phase))
            gradient = QRadialGradient(centre, radius * 1.4)
            inner, outer = QColor(color), QColor(color)
            inner.setAlpha(alpha)
            outer.setAlpha(0)
            gradient.setColorAt(0, inner)
            gradient.setColorAt(1, outer)
            painter.fillRect(self.rect(), gradient)


def hard_breaks(text):
    """Keep the model's line breaks (outside code blocks), like the web version did."""
    parts = re.split(r"(```.*?(?:```|\Z))", text, flags=re.S)
    for i in range(0, len(parts), 2):
        parts[i] = re.sub(r"(?<=\S)\n(?=[^\n])", "  \n", parts[i])
    return "".join(parts)


class TextView(QTextBrowser):
    """Read-only text that grows to fit its content. Model text can never run HTML or load files."""

    def __init__(self, parent=None):
        super().__init__(parent)
        self.raw = ""
        self.setFrameShape(QFrame.NoFrame)
        self.setOpenLinks(False)
        self.anchorClicked.connect(self._open)
        self.setVerticalScrollBarPolicy(Qt.ScrollBarAlwaysOff)
        self.setHorizontalScrollBarPolicy(Qt.ScrollBarAlwaysOff)
        self.setWordWrapMode(QTextOption.WrapAtWordBoundaryOrAnywhere)
        self.viewport().setAutoFillBackground(False)
        self.setSizePolicy(QSizePolicy.Expanding, QSizePolicy.Fixed)
        self.document().setDocumentMargin(1)
        self.document().documentLayout().documentSizeChanged.connect(lambda _: self._fit())
        self.setFixedHeight(22)

    def loadResource(self, kind, url):
        return QByteArray()  # no images from disk or network

    @staticmethod
    def _open(url: QUrl):
        if url.scheme() in ("http", "https"):
            QDesktopServices.openUrl(url)

    def set_plain(self, text):
        self.raw = text
        self.setPlainText(text)
        self._fit()

    def set_markdown(self, text):
        self.raw = text
        flags = QTextDocument.MarkdownFeature.MarkdownDialectGitHub | QTextDocument.MarkdownFeature.MarkdownNoHTML
        self.document().setMarkdown(hard_breaks(text), flags)
        self._shade_code()
        self._shade_inline_code()
        self._fit()

    def _shade_code(self):
        block = self.document().begin()
        while block.isValid():
            form = block.blockFormat()
            if form.hasProperty(QTextFormat.BlockCodeFence) or form.hasProperty(QTextFormat.BlockCodeLanguage):
                form.setBackground(QColor(0, 0, 0, 130))
                form.setLeftMargin(8)
                cursor = QTextCursor(block)
                cursor.setBlockFormat(form)
            block = block.next()

    def _shade_inline_code(self):
        found = []
        block = self.document().begin()
        while block.isValid():
            parts = block.begin()
            while not parts.atEnd():
                part = parts.fragment()
                if part.charFormat().fontFixedPitch():
                    found.append((part.position(), part.length()))
                parts += 1
            block = block.next()
        for start, length in found:
            cursor = QTextCursor(self.document())
            cursor.setPosition(start)
            cursor.setPosition(start + length, QTextCursor.KeepAnchor)
            form = QTextCharFormat()
            form.setBackground(QColor(255, 255, 255, 28))
            form.setForeground(QColor("#e5c07b"))
            cursor.mergeCharFormat(form)

    def _fit(self):
        self.document().setTextWidth(max(50, self.viewport().width()))
        height = int(self.document().size().height()) + 2
        if self.lineWrapMode() == QTextBrowser.WidgetWidth and height != self.height():
            self.setFixedHeight(height)

    def resizeEvent(self, event):
        super().resizeEvent(event)
        self._fit()

    def wheelEvent(self, event):
        event.ignore()  # let the chat scroll


class ChatInput(QPlainTextEdit):
    submitted = Signal()
    focus_changed = Signal(bool)

    def __init__(self, parent=None):
        super().__init__(parent)
        self.setObjectName("chatInput")
        self.setPlaceholderText("MESSAGE...")
        self.setTabChangesFocus(True)
        self.textChanged.connect(self._fit)
        self._fit()

    ROW = 38  # same height as the buttons beside it

    def _fit(self):
        self.ensurePolished()  # the style sheet font decides the line height
        line = self.fontMetrics().lineSpacing()
        margin = max(2, (self.ROW - line) // 2)
        if self.document().documentMargin() != margin:
            self.document().setDocumentMargin(margin)
        lines = max(1, int(self.document().size().height()))
        wanted = self.ROW if lines == 1 else lines * line + 2 * margin + 6  # spare pixels: no early scrolling
        self.setVerticalScrollBarPolicy(Qt.ScrollBarAsNeeded if wanted > 160 else Qt.ScrollBarAlwaysOff)
        self.setFixedHeight(min(160, wanted))
        if wanted <= 160:
            self.verticalScrollBar().setValue(0)

    def resizeEvent(self, event):
        super().resizeEvent(event)
        self._fit()

    def keyPressEvent(self, event):
        if event.key() in (Qt.Key_Return, Qt.Key_Enter) and not event.modifiers() & Qt.ShiftModifier:
            self.submitted.emit()
        else:
            super().keyPressEvent(event)

    def focusInEvent(self, event):
        super().focusInEvent(event)
        self.focus_changed.emit(True)

    def focusOutEvent(self, event):
        super().focusOutEvent(event)
        self.focus_changed.emit(False)

    def dragEnterEvent(self, event):
        if event.mimeData().hasUrls():
            event.ignore()  # the window handles dropped files
        else:
            super().dragEnterEvent(event)


class Chip(QFrame):
    closed = Signal()

    def __init__(self, parent=None):
        super().__init__(parent)
        self.setObjectName("chip")
        layout = QHBoxLayout(self)
        layout.setContentsMargins(8, 0, 2, 0)
        self.label = QLabel()
        self.label.setTextFormat(Qt.PlainText)
        self.button = QPushButton("×")
        self.button.setCursor(Qt.PointingHandCursor)
        self.button.clicked.connect(self.closed)
        layout.addWidget(self.label)
        layout.addWidget(self.button)
        self.hide()

    def show_text(self, text, closable=True):
        self.label.setText(text)
        self.button.setVisible(closable)
        self.show()


def label(text="", name=None, wrap=True, selectable=False):
    """A plain-text label (never interprets HTML from mail or model output)."""
    widget = QLabel()
    widget.setTextFormat(Qt.PlainText)
    widget.setText(str(text))
    widget.setWordWrap(wrap)
    if name:
        widget.setObjectName(name)
    if selectable:
        widget.setTextInteractionFlags(Qt.TextSelectableByMouse)
    return widget


def icon_button(name, tip, color=None, size=36):
    button = QPushButton()
    button.setObjectName("iconButton")
    button.setIcon(theme.icon(name, color or theme.TEXT2))
    button.setIconSize(QSize(18, 18))
    button.setFixedSize(size, size)
    button.setToolTip(tip)
    button.setAccessibleName(tip)
    button.setCursor(Qt.PointingHandCursor)
    return button


def copy_button(text, caption="COPY"):
    button = QPushButton(caption)
    button.setObjectName("copyButton")
    button.setCursor(Qt.PointingHandCursor)

    def copy():
        QGuiApplication.clipboard().setText(text() if callable(text) else text)
        button.setText("COPIED ✓")
        QTimer.singleShot(1400, button, lambda: button.setText(caption))

    button.clicked.connect(copy)
    return button


def repolish(widget, **properties):
    for key, value in properties.items():
        widget.setProperty(key, value)
    widget.style().unpolish(widget)
    widget.style().polish(widget)
