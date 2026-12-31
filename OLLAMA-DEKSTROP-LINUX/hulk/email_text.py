"""Turns raw email and model text into clean, formal plain text."""
import html
import re
from html.parser import HTMLParser

INVISIBLE = re.compile("[\u00ad\u034f\u061c\u180e\u200b-\u200f\u202a-\u202e\u2060-\u2064\ufeff]")
URL = r"(?:https?://|mailto:)[^\s<>()\[\]]+"
BLOCKS = {"p", "div", "br", "tr", "li", "table", "ul", "ol", "h1", "h2", "h3", "h4", "h5", "h6", "blockquote"}
HIDDEN = {"style", "script", "title"}


class _HTMLText(HTMLParser):
    def __init__(self):
        super().__init__()
        self.parts, self.hidden = [], 0

    def handle_starttag(self, tag, attrs):
        if tag in HIDDEN:
            self.hidden += 1
        elif tag in BLOCKS:
            self.parts.append("\n• " if tag == "li" else "\n")

    def handle_endtag(self, tag):
        if tag in HIDDEN:
            self.hidden = max(0, self.hidden - 1)
        elif tag in BLOCKS:
            self.parts.append("\n")

    def handle_data(self, data):
        if not self.hidden:
            self.parts.append(re.sub(r"\s+", " ", data))


def from_html(source):
    parser = _HTMLText()
    parser.feed(source)
    parser.close()
    return "".join(parser.parts)


def strip_markdown(text):
    text = re.sub(r"(?m)^[ \t]*#{1,6}[ \t]*", "", text)
    text = re.sub(r"\*\*|__(?=\S)|(?<=\S)__|`", "", text)
    return re.sub(r"(?m)^([ \t]*)\*[ \t]+", r"\1• ", text)


def clean_email(text):
    """Removes link addresses, divider lines, markdown marks and extra gaps."""
    text = INVISIBLE.sub("", html.unescape(text or "")).replace("\r", "").replace("\xa0", " ")
    text = re.sub(r"!\[[^\]]*\]\([^)]*\)", "", text)                    # images
    text, links = re.subn(r"\[([^\[\]]*)\]\(\s*" + URL + r"(?:\([^)]*\))?\s*\)", r"\1", text)
    text, wrapped = re.subn(r"[<(\[]\s*" + URL + r"\s*[>)\]]", "", text)
    text, bare = re.subn(URL, "", text)
    text = strip_markdown(text)
    lines = []
    for line in text.split("\n"):
        line = re.sub(r"[ \t]+", " ", line).strip()
        if re.fullmatch(r"(?:[-=_*~#|+.•·—–>] ?){3,}|[•|>*-]", line):
            line = ""
        if line or (lines and lines[-1]):
            lines.append(line)
    result = "\n".join(lines).strip()
    if result and links + wrapped + bare:
        result += "\n\nNote: Web links have been hidden. Open this email in Gmail to use them."
    return result


def shorten(text, limit):
    if len(text) <= limit:
        return text
    cut = text[:limit].rsplit(None, 1)[0].rstrip()
    return cut + " …\n\nNote: This message has been shortened. Open Gmail to read it in full."
