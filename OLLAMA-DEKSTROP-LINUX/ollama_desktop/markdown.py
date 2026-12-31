"""Markdown with ChatGPT-style code blocks: dark card, language, colours and a copy button."""
import re

from pygments.lexers import TextLexer, get_lexer_by_name, guess_lexer
from pygments.styles import get_style_by_name
from pygments.util import ClassNotFound
from PySide6.QtCore import Qt
from PySide6.QtGui import QColor, QTextCharFormat, QTextCursor
from PySide6.QtWidgets import QFrame, QHBoxLayout, QPlainTextEdit, QVBoxLayout, QWidget

from .widgets import TextView, copy_button, label

FENCE = re.compile(r"^[ \t]*(`{3,}|~{3,})[ \t]*([^`\n]*)$")
STYLE = get_style_by_name("one-dark")


def split_blocks(text):
    """[("text", "", body) | ("code", language, body)]. An unclosed fence runs to the end."""
    blocks, lines, fence, language, indent = [], [], "", "", 0

    def flush(kind):
        body = "\n".join(lines)
        if kind == "code" or body.strip():
            blocks.append((kind, language if kind == "code" else "", body))
        lines.clear()

    for line in text.split("\n"):
        match = FENCE.match(line)
        if not fence and match:
            flush("text")
            fence, info = match.group(1), match.group(2).strip()
            language = info.split()[0].strip("{}.") if info else ""
            indent = len(line) - len(line.lstrip())
        elif fence and match and not match.group(2).strip() and match.group(1).startswith(fence):
            flush("code")
            fence = ""
        else:
            # code inside a list is indented along with its fence
            lines.append(line[min(indent, len(line) - len(line.lstrip())):] if fence else line)
    flush("code" if fence else "text")
    return blocks


def _lexer(language, code):
    options = {"stripnl": False, "ensurenl": False}
    try:
        if language:
            return get_lexer_by_name(language, **options)
        return guess_lexer(code, **options) if len(code) > 20 else TextLexer(**options)
    except ClassNotFound:
        return TextLexer(**options)


class CodeText(QPlainTextEdit):
    """Highlighted code. Long lines scroll sideways; the chat scrolls up and down."""

    def __init__(self):
        super().__init__()
        self.setObjectName("codeText")
        self.setReadOnly(True)
        self.setFrameShape(QFrame.NoFrame)
        self.setLineWrapMode(QPlainTextEdit.NoWrap)
        self.setVerticalScrollBarPolicy(Qt.ScrollBarAlwaysOff)
        self.document().setDocumentMargin(12)
        self.horizontalScrollBar().rangeChanged.connect(lambda *_: self._fit())

    def show_code(self, language, code):
        self.clear()
        cursor = QTextCursor(self.document())
        for token, value in _lexer(language, code).get_tokens(code):
            style = STYLE.style_for_token(token)
            form = QTextCharFormat()
            form.setForeground(QColor("#" + (style["color"] or "abb2bf")))
            form.setFontItalic(style["italic"])
            cursor.insertText(value, form)
        self._fit()

    def _fit(self):
        self.ensurePolished()
        bar = self.horizontalScrollBar()
        height = self.document().blockCount() * self.fontMetrics().lineSpacing() + 26
        self.setFixedHeight(height + (bar.sizeHint().height() if bar.maximum() > 0 else 0))
        self.verticalScrollBar().setValue(0)

    def resizeEvent(self, event):
        super().resizeEvent(event)
        self._fit()

    def wheelEvent(self, event):
        move = event.angleDelta()
        if abs(move.x()) > abs(move.y()) or event.modifiers() & Qt.ShiftModifier:
            super().wheelEvent(event)
        else:
            event.ignore()


class CodeBlock(QFrame):
    def __init__(self):
        super().__init__()
        self.setObjectName("codeBlock")
        self.code, self.shown = "", None
        layout = QVBoxLayout(self)
        layout.setContentsMargins(1, 1, 1, 1)
        layout.setSpacing(0)
        head = QFrame()
        head.setObjectName("codeHead")
        row = QHBoxLayout(head)
        row.setContentsMargins(14, 4, 6, 4)
        self.title = label("code", "codeLanguage", wrap=False)
        row.addWidget(self.title)
        row.addStretch()
        row.addWidget(copy_button(lambda: self.code, "Copy code"))
        layout.addWidget(head)
        self.text = CodeText()
        layout.addWidget(self.text)

    def update_block(self, language, code):
        if (language, code) != self.shown:
            self.shown, self.code = (language, code), code
            self.title.setText(language.lower() or "code")
            self.text.show_code(language, code)


class MarkdownView(QWidget):
    """A reply: normal text and code cards. Updates in place while the reply streams."""

    def __init__(self):
        super().__init__()
        self.parts = []  # (kind, widget)
        self.layout_ = QVBoxLayout(self)
        self.layout_.setContentsMargins(0, 0, 0, 0)
        self.layout_.setSpacing(8)

    def set_markdown(self, text):
        blocks = split_blocks(text)
        for i, (kind, language, body) in enumerate(blocks):
            if i < len(self.parts) and self.parts[i][0] != kind:
                self._drop(i)
            if i == len(self.parts):
                widget = CodeBlock() if kind == "code" else TextView()
                self.parts.append((kind, widget))
                self.layout_.addWidget(widget)
            widget = self.parts[i][1]
            if kind == "code":
                widget.update_block(language, body)
            elif widget.raw != body:
                widget.set_markdown(body)
        self._drop(len(blocks))

    def _drop(self, start):
        while len(self.parts) > start:
            _, widget = self.parts.pop()
            widget.hide()
            widget.deleteLater()

    def set_plain(self, text):
        self._drop(0)
        view = TextView()
        view.set_plain(text)
        self.parts.append(("text", view))
        self.layout_.addWidget(view)
