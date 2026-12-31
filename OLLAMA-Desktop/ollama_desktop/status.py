"""Status window: health, model and request numbers, refreshed while open."""
import html
import os
import time

from PySide6.QtCore import QTimer
from PySide6.QtWidgets import QButtonGroup, QDialog, QHBoxLayout, QPushButton, QTextBrowser, QVBoxLayout

from . import settings, theme

STARTED = time.monotonic()


def memory():
    values = {}
    try:
        with open("/proc/meminfo") as file:
            for line in file:
                key, rest = line.split(":", 1)
                values[key] = int(rest.split()[0]) * 1024
    except (OSError, ValueError):
        pass
    return values


def gb(value):
    return f"{value / 1073741824:.1f} GB"


def e(value):
    return html.escape(str(value))


def row(name, value, state=None):
    colour = {"ok": theme.ACCENT, "bad": theme.DANGER, "warn": "#fbbf24", "off": theme.TEXT3}.get(state, "#0b0b12")
    return (f'<tr><td><span style="color:{colour}">●</span>&nbsp;&nbsp;{e(name)}</td>'
            f'<td align="right">{e(value)}</td></tr>')


def rows(*items):
    return f'<table width="100%" cellpadding="4">{"".join(items)}</table>'


def table(head, body, empty):
    if not body:
        return f'<p style="color:{theme.TEXT3}">{e(empty)}</p>'
    top = "".join(f'<th align="left" style="color:{theme.TEXT3}">{e(h)}</th>' for h in head)
    lines = "".join("<tr>" + "".join(f"<td>{e(c)}</td>" for c in r) + "</tr>" for r in body)
    return f'<table width="100%" cellpadding="4"><tr>{top}</tr>{lines}</table>'


def title(text):
    return f'<p style="color:{theme.TEXT3}; font-weight:700; font-size:11px">{e(text)}</p>'


class StatusDialog(QDialog):
    def __init__(self, engine, tracker, parent=None):
        super().__init__(parent)
        self.engine, self.tracker = engine, tracker
        self.tab, self.data, self.waiting = "overview", None, False
        self.setWindowTitle("OLLAMA — STATUS")
        self.resize(700, 540)
        layout = QVBoxLayout(self)
        tabs = QHBoxLayout()
        group = QButtonGroup(self)
        for key, caption in (("overview", "OVERVIEW"), ("model", "MODEL"), ("api", "API")):
            button = QPushButton(caption)
            button.setObjectName("tab")
            button.setCheckable(True)
            button.setChecked(key == self.tab)
            button.clicked.connect(lambda _=False, k=key: self.show_tab(k))
            group.addButton(button)
            tabs.addWidget(button)
        tabs.addStretch()
        layout.addLayout(tabs)
        self.view = QTextBrowser()
        self.view.setHtml("<p>Loading...</p>")
        layout.addWidget(self.view)
        self.timer = QTimer(self, interval=3000, timeout=self.refresh)

    def showEvent(self, event):
        super().showEvent(event)
        self.refresh()
        self.timer.start()

    def hideEvent(self, event):
        self.timer.stop()
        self.waiting = False
        super().hideEvent(event)

    def show_tab(self, tab):
        self.tab = tab
        self.render()

    def refresh(self):
        if self.waiting:
            return
        self.waiting = True

        def done(event):
            if event["type"] == "result":
                self.waiting = False
                data = event["data"]
                self.data = data if "ollama" in data else None
                self.render()
        self.engine.request("status", done)

    def render(self):
        bar = self.view.verticalScrollBar()
        at = bar.value()
        self.view.setHtml(getattr(self, "_" + self.tab)())
        bar.setValue(at)

    def _overview(self):
        r, mem = self.data, memory()
        last = r["responses"][0] if r and r["responses"] else None
        web = r["web"] if r else {}
        used = mem.get("SwapTotal", 0) - mem.get("SwapFree", 0)
        out = title("HEALTH") + rows(
            row("Qt app", f"up {int((time.monotonic() - STARTED) // 60)} min", "ok"),
            row("Rust engine", "running" if self.engine.running() and r else "not responding",
                "ok" if r else "bad"),
            row("Ollama", f"v{r['ollama']['version']} · {r['ollama']['ms']} ms" if r and r["ollama"]["ok"]
                else "offline", "ok" if r and r["ollama"]["ok"] else "bad"),
            row("Web search", (web.get("last") or "key saved") if web.get("key") else "no key: /webconnect",
                ("bad" if web.get("ok") is False else "ok") if web.get("key") else "off"),
            row("Gmail", "sign-in saved" if settings.token_file().exists() else "not connected: /gmailconnect",
                "ok" if settings.token_file().exists() else "off"),
            row("Last chat error", r["last_error"], "bad") if r and r["last_error"] else "")
        out += title("LAST RESPONSE")
        out += rows(row("First word", f"{last['first_word']:.1f} s"), row("Total time", f"{last['total']:.1f} s"),
                    row("Speed", f"{last['tokens_per_sec']:.1f} tokens/s")) if last else \
            f'<p style="color:{theme.TEXT3}">Ask something first.</p>'
        if mem:
            out += title("MEMORY") + rows(
                row("RAM available", f"{gb(mem['MemAvailable'])} of {gb(mem['MemTotal'])}",
                    "warn" if mem["MemAvailable"] < 1.5 * 1073741824 else "ok"),
                row("Swap used", f"{gb(used)} of {gb(mem['SwapTotal'])}", "warn" if used > 1073741824 else "ok")
                if mem.get("SwapTotal") else "")
        return out

    def _model(self):
        r = self.data
        if not r:
            return "<p>Rust engine is not responding.</p>"
        return title("LOADED IN OLLAMA") + table(
            ["Model", "Size", "GPU", "Context"],
            [[m.get("name"), gb(m.get("size", 0)),
              f"{round(100 * m.get('size_vram', 0) / m['size']) if m.get('size') else 0}%",
              m.get("context_length", "-")] for m in r["ollama"]["loaded"]],
            "No model is loaded right now.") + title("RESPONSE TIMES (newest first)") + table(
            ["Model", "First word", "Load", "Prompt", "Answer", "Total", "tok/s"],
            [[x["model"], f"{x['first_word']:.1f} s", f"{x['load']:.1f} s",
              f"{x['prompt']:.1f} s ({x['prompt_tokens']})", f"{x['write']:.1f} s ({int(x['tokens'])})",
              f"{x['total']:.1f} s", f"{x['tokens_per_sec']:.1f}"] for x in r["responses"]],
            "No finished responses yet.")

    def _api(self):
        out = title("REQUESTS SINCE START") + table(
            ["Action", "Service", "Calls", "Errors", "Last time"],
            [[n, a["service"], a["calls"], a["errors"], "-" if a["ms"] is None else f"{a['ms']} ms"]
             for n, a in self.tracker.rows.items()], "No requests.")
        if self.data:
            c = self.data["config"]
            out += title("SETTINGS") + rows(
                row("Chat model", c["model"]), row("Ollama address", c["ollama"]), row("Context size", c["num_ctx"]),
                row("Keep model loaded", c["keep_alive"]),
                row("Document text per question", f"{c['rag_chars']} characters"),
                row("Meaning-based search", "on" if c["semantic"] else "off"),
                row("Documents in memory", c["documents"]), row("Settings file", settings.ENV_FILE))
        return out
