"""Turn an attached file into pages of text for the engine."""
import io
import zipfile
from pathlib import Path
from xml.etree import ElementTree

MAX_UPLOAD = 16 * 1024 * 1024
TEXT_EXTS = set((
    ".txt .md .markdown .rst .py .js .jsx .ts .tsx .html .htm .css .scss .sass .c .cpp .cc .cxx .h .hpp "
    ".java .kt .go .rs .swift .rb .php .pl .sh .bash .zsh .fish .ps1 .json .xml .yaml .yml .toml .ini .cfg "
    ".conf .sql .r .m .lua .dart .scala .groovy .clj .cs .vb .fs .fsx .pas .dpr .log .csv .tsv .tex .bib "
    ".dockerfile .makefile .cmake .gradle .podfile").split())


def pdf_pages(data):
    import PyPDF2
    reader = PyPDF2.PdfReader(io.BytesIO(data))
    return [{"page": n, "text": page.extract_text() or ""} for n, page in enumerate(reader.pages, 1)]


def docx_pages(data):
    ns = "{http://schemas.openxmlformats.org/wordprocessingml/2006/main}"
    with zipfile.ZipFile(io.BytesIO(data)) as z:
        if z.getinfo("word/document.xml").file_size > 50 * 1024 * 1024:
            raise ValueError("Document is too large")
        root = ElementTree.fromstring(z.read("word/document.xml"))
    lines = ["".join(t.text or "" for t in p.iter(ns + "t")) for p in root.iter(ns + "p")]
    return [{"page": None, "text": "\n".join(lines)}]


def extract(filename):
    """Return (name, pages). Raises ValueError with a message for the user."""
    path = Path(filename)
    name = path.name
    ext = (path.suffix or (name if name.startswith(".") else f".{name}")).lower()
    reader = {".pdf": pdf_pages, ".docx": docx_pages}.get(ext)
    if not reader and ext not in TEXT_EXTS:
        raise ValueError(f"UNSUPPORTED FILE TYPE: {ext}")
    if not path.is_file():
        raise ValueError("NOT A FILE")
    if path.stat().st_size > MAX_UPLOAD:
        raise ValueError("FILE IS LARGER THAN 16 MB")
    data = path.read_bytes()
    if reader:
        try:
            return name, reader(data)
        except Exception as error:
            raise ValueError(f"COULD NOT READ FILE: {error}") from None
    if b"\0" in data:
        raise ValueError("THIS LOOKS LIKE A BINARY FILE")
    try:
        text = data.decode("utf-8")
    except UnicodeDecodeError:
        text = data.decode("latin-1")
    return name, [{"page": None, "text": text}]
