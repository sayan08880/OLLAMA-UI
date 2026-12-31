"""Where files live, .env loading and Gmail credential saving."""
import json
import os
import shutil
import sys
from pathlib import Path

from dotenv import load_dotenv

ROOT = Path(__file__).resolve().parent.parent

def _default_home():
    if sys.platform == "win32":
        base = Path(os.getenv("LOCALAPPDATA") or Path.home() / "AppData" / "Local")
        return base / "ollama-desktop"
    return Path(os.getenv("XDG_CONFIG_HOME") or Path.home() / ".config") / "ollama-desktop"

HOME = Path(os.getenv("OLLAMA_DESKTOP_HOME") or _default_home())
ENV_FILE = HOME / ".env"
_ico = ROOT / "assets" / "ollama-desktop.ico"
_svg = ROOT / "assets" / "ollama-desktop.svg"
ICON = _ico if (sys.platform == "win32" and _ico.is_file()) else _svg


def prepare():
    """Create the config folder and .env on first run, then load it."""
    HOME.mkdir(parents=True, exist_ok=True)
    try:
        if sys.platform != "win32":
            os.chmod(HOME, 0o700)
    except OSError:
        pass
    if not ENV_FILE.exists() and (ROOT / ".env.example").exists():
        shutil.copy(ROOT / ".env.example", ENV_FILE)
    if ENV_FILE.exists():
        try:
            if sys.platform != "win32":
                os.chmod(ENV_FILE, 0o600)
        except OSError:
            pass
        load_dotenv(ENV_FILE)


def _path(var, default):
    path = Path(os.getenv(var) or default)
    return path if path.is_absolute() else HOME / path


def credentials_file():
    return _path("GMAIL_CLIENT_FILE", "credentials.json")


def token_file():
    return _path("GMAIL_TOKEN_FILE", "token.json")


def engine_binary():
    names = ("ollama-engine.exe", "ollama-engine")
    candidates = []
    env = os.getenv("OLLAMA_ENGINE")
    if env:
        candidates.append(env)
    # PyInstaller onefile/onedir
    meipass = getattr(sys, "_MEIPASS", None)
    if meipass:
        for name in names:
            candidates.append(Path(meipass) / "bin" / name)
            candidates.append(Path(meipass) / name)
    # next to the frozen EXE
    if getattr(sys, "frozen", False):
        exe_dir = Path(sys.executable).resolve().parent
        for name in names:
            candidates.append(exe_dir / "bin" / name)
            candidates.append(exe_dir / name)
    for name in names:
        candidates.append(ROOT / "bin" / name)
        candidates.append(ROOT / "engine" / "target" / "release" / name)
    for path in candidates:
        if path and Path(path).is_file():
            return str(path)
    return None


def save_gmail_credentials(source):
    """Validate a Google 'Desktop app' client file and store it (owner only)."""
    raw = Path(source).read_bytes()
    if len(raw) > 64 * 1024:
        raise ValueError("THAT FILE IS TOO LARGE TO BE A CREDENTIALS FILE")
    try:
        data = json.loads(raw)
    except ValueError:
        raise ValueError("THAT IS NOT VALID JSON") from None
    if not isinstance(data, dict):
        raise ValueError("NOT A DESKTOP APP CREDENTIALS FILE. SEE /GMAILHELP")
    if data.get("web"):
        raise ValueError('THIS IS A "WEB APPLICATION" CLIENT. CREATE A "DESKTOP APP" CLIENT INSTEAD.')
    client = data.get("installed") or {}
    if not client.get("client_id") or not client.get("client_secret"):
        raise ValueError("NOT A DESKTOP APP CREDENTIALS FILE. SEE /GMAILHELP")
    target = credentials_file()
    target.parent.mkdir(parents=True, exist_ok=True)
    if sys.platform == "win32":
        target.write_text(json.dumps(data), encoding="utf-8")
    else:
        fd = os.open(target, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
        with os.fdopen(fd, "w") as file:
            json.dump(data, file)
        os.chmod(target, 0o600)
    token_file().unlink(missing_ok=True)  # an old sign-in belongs to the old client
