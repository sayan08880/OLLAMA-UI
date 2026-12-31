import os
from pathlib import Path
from dotenv import load_dotenv

# Settings, .env and Gmail files live in the user's config folder
_home = Path(os.getenv("OLLAMA_DESKTOP_HOME") or
             Path(os.getenv("XDG_CONFIG_HOME") or Path.home() / ".config") / "ollama-desktop")
load_dotenv(_home / ".env")

OLLAMA_URL = os.getenv("OLLAMA_URL", "http://localhost:11434").rstrip("/")
OLLAMA_MODEL = os.getenv("OLLAMA_MODEL", "qwen2.5:1.5b")

OLLAMA_NUM_CTX = int(os.getenv("OLLAMA_NUM_CTX") or 4096)
OLLAMA_KEEP_ALIVE = os.getenv("OLLAMA_KEEP_ALIVE", "30m")

SEARXNG_URL = (os.getenv("SEARXNG_URL") or "http://localhost:8888").rstrip("/")

GMAIL_CLIENT_FILE = os.getenv("GMAIL_CLIENT_FILE", "credentials.json")
GMAIL_TOKEN_FILE = os.getenv("GMAIL_TOKEN_FILE", "token.json")

# Resolve relative paths against the config folder
if not os.path.isabs(GMAIL_CLIENT_FILE):
    GMAIL_CLIENT_FILE = str(_home / GMAIL_CLIENT_FILE)
if not os.path.isabs(GMAIL_TOKEN_FILE):
    GMAIL_TOKEN_FILE = str(_home / GMAIL_TOKEN_FILE)

try:
    GMAIL_MAX_READ = int(os.getenv("GMAIL_MAX_READ", "5"))
except ValueError:
    GMAIL_MAX_READ = 5

GMAIL_MAX_READ = max(1, min(5, GMAIL_MAX_READ))

GMAIL_SCOPES = [
    "https://www.googleapis.com/auth/gmail.readonly",
    "https://www.googleapis.com/auth/gmail.compose",
]

APP_NAME = "OLLAMA UI + HULK"
APP_VERSION = "6.1.0"
