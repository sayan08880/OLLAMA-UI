"""Gmail actions (the old web worker's routes as plain functions, run in threads)."""


def _count(value):
    return max(1, min(5, int(value)))


def status():
    try:
        from hulk.gmail_service import gmail_connection_status
        ok, message = gmail_connection_status()
        return {"connected": ok, "ok": ok, "message": message.upper()}
    except Exception as error:
        return {"connected": False, "ok": False, "message": str(error).upper()}


def connect():
    try:
        from hulk.gmail_service import connect_gmail, gmail_connection_status
        connect_gmail()  # opens Google's sign-in page in your browser
        ok, message = gmail_connection_status()
        return {"ok": ok, "message": message.upper()}
    except FileNotFoundError:
        return {"ok": False, "message": "NO CREDENTIALS YET. TYPE /GMAILCONNECT"}
    except Exception as error:
        return {"ok": False, "message": f"CONNECT FAILED: {error}".upper()}


def read(count):
    try:
        from hulk.email_text import shorten
        from hulk.gmail_service import fetch_latest_emails
        emails = fetch_latest_emails(_count(count))
        for email in emails:
            email["body"] = shorten(email["body"], 2000)
        return {"ok": True, "emails": emails, "count": len(emails)}
    except Exception as error:
        return {"ok": False, "message": str(error).upper()}


def analyze(count, model, progress, cancelled):
    """Reports each result as soon as it is ready."""
    try:
        from hulk.gmail_service import fetch_latest_emails
        from hulk.gmail_ai import analyze_email
        emails = fetch_latest_emails(_count(count))
    except Exception as error:
        return {"ok": False, "message": str(error).upper()}
    if not emails:
        return {"ok": False, "message": "NO EMAILS FOUND"}
    results = []
    progress({"total": len(emails), "results": []})
    for email in emails:
        if cancelled():
            break
        result = {k: email[k] for k in ("number", "from", "subject", "date")}
        try:
            result["summary"] = analyze_email(email, model)
        except Exception as error:
            result["summary"] = f"ERROR: {error}"
        results.append(result)
        progress({"total": len(emails), "results": list(results)})
    return {"ok": True, "results": results}


def split_draft(text):
    subject, body = "DRAFT", text
    upper = text.upper()
    if "SUBJECT:" in upper and "BODY:" in upper:
        at = upper.index("BODY:")
        head, body = text[:at], text[at + 5:].strip()
        start = head.upper().find("SUBJECT:")
        subject = head[start + 8:].strip().split("\n")[0].strip() if start >= 0 else ""
        subject = subject or "NO SUBJECT"
    return subject, body


def draft(recipient, topic, save, model):
    try:
        from hulk.gmail_ai import generate_email_draft
        text = generate_email_draft(recipient, topic, model)
        if text.startswith("ERROR:"):
            return {"ok": False, "message": text.upper()}
        subject, body = split_draft(text)
        draft_id = None
        if save:
            from hulk.gmail_service import create_gmail_draft
            draft_id = create_gmail_draft(recipient, subject, body)
        return {"ok": True, "subject": subject, "body": body, "saved": save, "draft_id": draft_id}
    except Exception as error:
        return {"ok": False, "message": str(error).upper()}
