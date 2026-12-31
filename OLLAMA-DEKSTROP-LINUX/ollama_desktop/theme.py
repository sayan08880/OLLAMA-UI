"""Colours, icons and the style sheet (black glass look of the web version)."""
from PySide6.QtCore import QByteArray, QRectF, Qt
from PySide6.QtGui import QIcon, QPainter, QPixmap
from PySide6.QtSvg import QSvgRenderer

BG, TEXT, TEXT2, TEXT3 = "#05050a", "#f1f2f8", "#aab0c4", "#737a93"
ACCENT, ACCENT2, VIOLET, GMAIL, DANGER = "#34d399", "#6ee7b7", "#8b5cf6", "#ff5a4d", "#f87171"

_PATHS = {
    "layers": '<path d="M12 2L2 7l10 5 10-5-10-5z"/><path d="M2 17l10 5 10-5"/><path d="M2 12l10 5 10-5"/>',
    "caret": '<polyline points="6 9 12 15 18 9"/>',
    "status": '<rect x="5" y="5" width="14" height="14" rx="2"/><rect x="9" y="9" width="6" height="6"/>'
              '<path d="M9 2v3M15 2v3M9 19v3M15 19v3M2 9h3M2 15h3M19 9h3M19 15h3"/>',
    "plus": '<line x1="12" y1="5" x2="12" y2="19"/><line x1="5" y1="12" x2="19" y2="12"/>',
    "trash": '<polyline points="3 6 5 6 21 6"/><path d="M19 6l-1 14a2 2 0 0 1-2 2H8a2 2 0 0 1-2-2L5 6"/>'
             '<path d="M10 11v6M14 11v6M9 6V4a1 1 0 0 1 1-1h4a1 1 0 0 1 1 1v2"/>',
    "clip": '<path d="M21.44 11.05l-9.19 9.19a6 6 0 0 1-8.49-8.49l9.19-9.19a4 4 0 0 1 5.66 5.66l-9.2 9.19'
            'a2 2 0 0 1-2.83-2.83l8.49-8.48"/>',
    "globe": '<circle cx="12" cy="12" r="10"/><line x1="2" y1="12" x2="22" y2="12"/><path d="M12 2a15.3 15.3 0 0 1 4 10 '
             '15.3 15.3 0 0 1-4 10 15.3 15.3 0 0 1-4-10 15.3 15.3 0 0 1 4-10z"/>',
    "mail": '<path d="M4 4h16c1.1 0 2 .9 2 2v12c0 1.1-.9 2-2 2H4c-1.1 0-2-.9-2-2V6c0-1.1.9-2 2-2z"/>'
            '<polyline points="22,6 12,13 2,6"/>',
    "send": '<path fill="{c}" stroke="none" d="M3.5 4.5L20.5 12L3.5 19.5V14.2L13.5 12L3.5 9.8Z"/>',
    "stop": '<rect fill="{c}" stroke="none" x="5" y="5" width="14" height="14" rx="2"/>',
}


def pixmap(name, color, size=18, width=2.0, ratio=2):
    svg = (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" fill="none" stroke="{color}" '
           f'stroke-width="{width}" stroke-linecap="round" stroke-linejoin="round">'
           f'{_PATHS[name].replace("{c}", color)}</svg>')
    image = QPixmap(size * ratio, size * ratio)
    image.fill(Qt.transparent)
    painter = QPainter(image)
    QSvgRenderer(QByteArray(svg.encode())).render(painter, QRectF(0, 0, size * ratio, size * ratio))
    painter.end()
    image.setDevicePixelRatio(ratio)
    return image


def icon(name, color=TEXT2, size=18):
    return QIcon(pixmap(name, color, size))


STYLE = f"""
QWidget {{ color: {TEXT}; font-family: "Inter", "Noto Sans", "Cantarell", sans-serif; font-size: 13px; }}
QToolTip {{ background: #14141f; color: {TEXT}; border: 1px solid #2c2c3a; padding: 4px 8px; }}
QScrollArea, QScrollArea > QWidget > QWidget {{ background: transparent; border: none; }}
QScrollBar:vertical {{ background: transparent; width: 8px; margin: 0; }}
QScrollBar::handle:vertical {{ background: rgba(255,255,255,0.14); border-radius: 3px; min-height: 30px; }}
QScrollBar:horizontal {{ background: transparent; height: 8px; }}
QScrollBar::handle:horizontal {{ background: rgba(255,255,255,0.14); border-radius: 3px; }}
QScrollBar::add-line, QScrollBar::sub-line, QScrollBar::add-page, QScrollBar::sub-page {{ width: 0; height: 0; background: none; }}

#topbar, #inputBox {{ background: rgba(255,255,255,14); border: 1px solid rgba(255,255,255,36); }}
#topbar {{ border-radius: 18px; }}
#inputBox {{ border-radius: 24px; }}
#inputBox[focused="true"] {{ border-color: rgba(139,92,246,170); }}
#logo {{ font-weight: 700; font-size: 15px; letter-spacing: 1px; }}

QPushButton {{ background: rgba(255,255,255,14); border: 1px solid rgba(255,255,255,36); border-radius: 12px;
    padding: 7px 14px; }}
QPushButton:hover {{ background: rgba(255,255,255,30); }}
QPushButton:disabled {{ color: {TEXT3}; }}
QPushButton#iconButton {{ background: transparent; border: 1px solid transparent; border-radius: 12px; padding: 0; }}
QPushButton#iconButton:hover {{ background: rgba(255,255,255,30); }}
QPushButton#iconButton[tone="web"]:checked {{ background: rgba(52,211,153,42); }}
QPushButton#iconButton[tone="gmail"]:checked {{ background: rgba(255,90,77,42); }}
QPushButton#sendButton {{ border: none; border-radius: 13px; padding: 0;
    background: qlineargradient(x1:0,y1:0,x2:1,y2:1, stop:0 #a78bfa, stop:0.6 #6366f1, stop:1 #3b82f6); }}
QPushButton#sendButton[stopping="true"] {{ background: rgba(248,113,113,90); }}
QPushButton#modelPill {{ border-radius: 14px; padding: 5px 12px; color: {TEXT2}; }}
QPushButton#modelPill::menu-indicator {{ width: 0; }}
QMenu {{ background: #12121c; border: 1px solid #2c2c3a; padding: 6px; }}
QMenu::item {{ padding: 8px 28px 8px 12px; border-radius: 8px; color: {TEXT2}; }}
QMenu::item:selected {{ background: #23232f; color: {TEXT}; }}
QMenu::item:checked {{ color: {ACCENT2}; }}

QPlainTextEdit#chatInput {{ background: transparent; border: none; font-size: 14px; }}
QTextBrowser {{ background: transparent; border: none; font-size: 14px; }}
QLineEdit, QPlainTextEdit#field {{ background: rgba(0,0,0,90); border: 1px solid rgba(255,255,255,26);
    border-radius: 12px; padding: 9px 12px; }}
QLineEdit:focus, QPlainTextEdit#field:focus {{ border-color: {VIOLET}; }}

#chip {{ border-radius: 12px; padding: 3px 4px; background: rgba(255,255,255,14); border: 1px solid rgba(255,255,255,36); }}
#chip QLabel {{ font-size: 11px; color: {TEXT2}; background: transparent; border: none; }}
#chip QPushButton {{ background: transparent; border: none; padding: 0 4px; font-size: 13px; }}

#userBubble {{ background: qlineargradient(x1:0,y1:0,x2:1,y2:1, stop:0 rgba(59,130,246,97), stop:1 rgba(139,92,246,87));
    border: 1px solid rgba(139,162,255,90); border-radius: 18px; border-top-right-radius: 5px; }}
#aiBubble {{ background: rgba(255,255,255,14); border: 1px solid rgba(255,255,255,36); border-radius: 18px;
    border-top-left-radius: 5px; }}
#plainBubble {{ background: transparent; border: none; }}
#userAvatar, #aiAvatar {{ border-radius: 10px; font-weight: 700; font-size: 12px; border: 1px solid rgba(255,255,255,36); }}
#userAvatar {{ background: qlineargradient(x1:0,y1:0,x2:1,y2:1, stop:0 #3b82f6, stop:1 #8b5cf6); }}
#aiAvatar {{ background: rgba(255,255,255,23); color: {ACCENT}; }}
#codeBlock {{ background: #0d0d0d; border: 1px solid rgba(255,255,255,30); border-radius: 12px; }}
#codeHead {{ background: #2a2a2e; border: none; border-top-left-radius: 11px; border-top-right-radius: 11px; }}
#codeLanguage {{ color: {TEXT2}; font-size: 12px; background: transparent; }}
QPlainTextEdit#codeText {{ background: transparent; border: none; selection-background-color: #3e4451;
    font-family: "JetBrains Mono", "Fira Code", "DejaVu Sans Mono", monospace; font-size: 13px; }}
#muted {{ color: {TEXT2}; font-size: 12px; }}
#small {{ color: {TEXT3}; font-size: 11px; }}
#copyButton {{ font-size: 10px; font-weight: 700; padding: 3px 10px; border-radius: 8px; color: {TEXT2}; }}

#mailCard {{ background: rgba(255,255,255,14); border: 1px solid rgba(255,255,255,36);
    border-left: 3px solid {GMAIL}; border-radius: 18px; }}
#draftCard {{ background: rgba(255,255,255,14); border: 1px solid rgba(255,255,255,36);
    border-left: 3px solid {VIOLET}; border-radius: 18px; }}
#mailBox {{ background: rgba(0,0,0,70); border: 1px solid rgba(255,255,255,20); border-radius: 12px; }}
#quote {{ background: rgba(139,92,246,26); border: 1px solid rgba(139,92,246,72); border-radius: 10px; }}
#section {{ color: {TEXT3}; font-size: 10px; font-weight: 700; letter-spacing: 1px; }}

#gmailPanel {{ background: rgba(24,18,26,225); border: 1px solid rgba(255,90,77,82); border-radius: 24px; }}
#gmailTitle {{ color: {GMAIL}; font-weight: 700; font-size: 11px; letter-spacing: 1px; }}
#gmailSubmit {{ border: none; color: white; font-weight: 700; padding: 11px;
    background: qlineargradient(x1:0,y1:0,x2:1,y2:1, stop:0 #ff6b5e, stop:1 #e2362a); }}
#countChip {{ font-weight: 700; padding: 0; }}
#countChip:checked {{ background: {GMAIL}; border-color: {GMAIL}; }}

QDialog {{ background: #0b0b12; }}
#tab:checked {{ border-color: {ACCENT}; }}
"""
