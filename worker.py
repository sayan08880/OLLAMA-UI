#!/usr/bin/env python3
"""
Private helper for server.js: PDF/DOCX text extraction and Gmail.
It is started by Node automatically and is not meant to be opened in a browser.
"""
import io
import json
import os
import sys
import threading
import time
import zipfile
from xml.etree import ElementTree

from flask import Flask, Response, abort, jsonify, request

app = Flask(__name__)
app.config["MAX_CONTENT_LENGTH"] = 16 * 1024 * 1024
TOKEN = os.getenv("WORKER_TOKEN", "")


@app.before_request
def check_token():
    if not TOKEN or request.headers.get("X-Worker-Token") != TOKEN:
        abort(403)


@app.route("/health")
def health():
    return jsonify({"ok": True})


# ── Document text extraction ────────────────────────────

def pdf_pages(data):
    import PyPDF2
    reader = PyPDF2.PdfReader(io.BytesIO(data))
    return [{"page": n, "text": page.extract_text() or ""}
            for n, page in enumerate(reader.pages, 1)]


def docx_pages(data):
    ns = "{http://schemas.openxmlformats.org/wordprocessingml/2006/main}"
    with zipfile.ZipFile(io.BytesIO(data)) as z:
        if z.getinfo("word/document.xml").file_size > 50 * 1024 * 1024:
            raise ValueError("Document is too large")
        root = ElementTree.fromstring(z.read("word/document.xml"))
    lines = ["".join(t.text or "" for t in p.iter(ns + "t")) for p in root.iter(ns + "p")]
    return [{"page": None, "text": "\n".join(lines)}]


@app.route("/extract", methods=["POST"])
def extract():
    reader = {"pdf": pdf_pages, "docx": docx_pages}.get(request.args.get("type"))
    if not reader:
        return jsonify({"error": "UNSUPPORTED TYPE"}), 400
    try:
        return jsonify({"pages": reader(request.get_data())})
    except Exception as e:
        return jsonify({"error": f"COULD NOT READ FILE: {e}"}), 400


# ── Gmail ───────────────────────────────────────────────

def email_count(data):
    try:
        return max(1, min(5, int(data.get("count", 5))))
    except (TypeError, ValueError):
        return 5


@app.route("/gmail/status")
def gmail_status():
    try:
        from hulk.gmail_service import gmail_connection_status
        ok, msg = gmail_connection_status()
        return jsonify({"connected": ok, "message": msg.upper()})
    except Exception as e:
        return jsonify({"connected": False, "message": str(e).upper()})


@app.route("/gmail/connect", methods=["POST"])
def gmail_connect():
    try:
        from hulk.gmail_service import connect_gmail, gmail_connection_status
        connect_gmail()
        ok, msg = gmail_connection_status()
        return jsonify({"ok": ok, "message": msg.upper()})
    except FileNotFoundError:
        return jsonify({"ok": False, "message": "NO CREDENTIALS YET. TYPE /GMAILCONNECT"}), 400
    except Exception as e:
        return jsonify({"ok": False, "message": f"CONNECT FAILED: {e}".upper()}), 500


@app.route("/gmail/read", methods=["POST"])
def gmail_read():
    data = request.get_json(silent=True) or {}
    try:
        from hulk.gmail_service import fetch_latest_emails
        emails = [{k: (e[k][:2000] if k == "body" else e[k])
                   for k in ("number", "from", "subject", "date", "body", "id")}
                  for e in fetch_latest_emails(email_count(data))]
        return jsonify({"ok": True, "emails": emails, "count": len(emails)})
    except Exception as e:
        return jsonify({"ok": False, "message": str(e).upper()}), 500


@app.route("/gmail/analyze", methods=["POST"])
def gmail_analyze():
    """Streams one JSON line per email, so the first result shows early."""
    data = request.get_json(silent=True) or {}
    model = data.get("model")
    try:
        from hulk.gmail_service import fetch_latest_emails
        from hulk.gmail_ai import analyze_email
        emails = fetch_latest_emails(email_count(data))
        if not emails:
            return jsonify({"ok": False, "message": "NO EMAILS FOUND"})
    except Exception as e:
        return jsonify({"ok": False, "message": str(e).upper()}), 500

    def lines():
        yield json.dumps({"total": len(emails)}) + "\n"
        for email in emails:
            result = {k: email[k] for k in ("number", "from", "subject", "date")}
            try:
                result["summary"] = analyze_email(email, model)
            except Exception as e:
                result["summary"] = f"ERROR: {e}"
            yield json.dumps(result) + "\n"

    return Response(lines(), mimetype="application/x-ndjson")


@app.route("/gmail/draft", methods=["POST"])
def gmail_draft():
    data = request.get_json(silent=True) or {}
    recipient = (data.get("recipient") or "").strip()
    topic = (data.get("topic") or "").strip()
    save = bool(data.get("save", False))
    if not recipient or not topic:
        return jsonify({"ok": False, "message": "RECIPIENT AND TOPIC ARE REQUIRED"}), 400

    try:
        from hulk.gmail_ai import generate_email_draft
        text = generate_email_draft(recipient, topic, data.get("model"))
        if text.startswith("ERROR:"):
            return jsonify({"ok": False, "message": text.upper()})

        subject, body = "DRAFT", text
        upper = text.upper()
        if "SUBJECT:" in upper and "BODY:" in upper:
            at = upper.index("BODY:")
            head, body = text[:at], text[at + 5:].strip()
            start = head.upper().find("SUBJECT:")
            subject = head[start + 8:].strip().split("\n")[0].strip() if start >= 0 else ""
            subject = subject or "NO SUBJECT"

        draft_id = None
        if save:
            from hulk.gmail_service import create_gmail_draft
            draft_id = create_gmail_draft(recipient, subject, body)
        return jsonify({"ok": True, "subject": subject, "body": body, "full": text,
                        "saved": save, "draft_id": draft_id})
    except Exception as e:
        return jsonify({"ok": False, "message": str(e).upper()}), 500


def exit_with_parent():
    """Stop if Node is gone (for example it was force-killed)."""
    parent = int(os.getenv("PARENT_PID", "0"))
    while parent and os.getppid() == parent:
        time.sleep(2)
    if parent and os.name != "nt":
        os._exit(0)


if __name__ == "__main__":
    if not TOKEN:
        sys.exit("Do not run this directly. Start the app with: ./start.sh  (or: node server.js)")
    if os.name != "nt":
        threading.Thread(target=exit_with_parent, daemon=True).start()
    import logging
    logging.getLogger("werkzeug").setLevel(logging.WARNING)
    app.run(host="127.0.0.1", port=int(os.environ["WORKER_PORT"]), threaded=True)
