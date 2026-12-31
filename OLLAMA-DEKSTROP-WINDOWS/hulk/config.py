import os
import sys
from pathlib import Path
from dotenv import load_dotenv

def _default_home():
    if sys.platform == "win32":
        base = Path(os.getenv("LOCALAPPDATA") or Path.home() / "AppData" / "Local")
        return base / "ollama-desktop"
    return Path(os.getenv("XDG_CONFIG_HOME") or Path.home() / ".config") / "ollama-desktop"

_home = Path(os.getenv("OLLAMA_DESKTOP_HOME") or _default_home())
_env = _home / ".env"
if _env.exists():
    load_dotenv(_env)

GMAIL_CLIENT_FILE = os.getenv("GMAIL_CLIENT_FILE", "credentials.json")
GMAIL_TOKEN_FILE = os.getenv("GMAIL_TOKEN_FILE", "token.json")
OLLAMA_HOST = os.getenv("OLLAMA_HOST", "http://127.0.0.1:11434")
OLLAMA_MODEL = os.getenv("OLLAMA_MODEL", "qwen2.5:1.5b")
SEARXNG_URL = os.getenv("SEARXNG_URL", "").rstrip("/")

# Resolve relative paths against the config folder
if not os.path.isabs(GMAIL_CLIENT_FILE):
    GMAIL_CLIENT_FILE = str(_home / GMAIL_CLIENT_FILE)
if not os.path.isabs(GMAIL_TOKEN_FILE):
    GMAIL_TOKEN_FILE = str(_home / GMAIL_TOKEN_FILE)

APP_NAME = "OLLAMA UI + HULK"
APP_VERSION = "6.1.0"
