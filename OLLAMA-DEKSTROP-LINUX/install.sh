#!/usr/bin/env bash
# OLLAMA desktop app installer for Arch Linux and Ubuntu (and their relatives).
set -euo pipefail

SRC="$(cd "$(dirname "$(readlink -f "$0")")" && pwd)"
DATA="${XDG_DATA_HOME:-$HOME/.local/share}"
APP="$DATA/ollama-desktop"
CONFIG="${XDG_CONFIG_HOME:-$HOME/.config}/ollama-desktop"
BIN="$HOME/.local/bin"
ICONS="$DATA/icons/hicolor"
ENTRY="$DATA/applications/ollama-desktop.desktop"
MIN_RUST=1.89

YES=0 SYSTEM=1 SEARXNG="" CREDENTIALS=""

say()  { printf '\n\033[1;32m==>\033[0m \033[1m%s\033[0m\n' "$*"; }
warn() { printf '\033[1;33m[!]\033[0m %s\n' "$*"; }
die()  { printf '\033[1;31m[x]\033[0m %s\n' "$*" >&2; exit 1; }
have() { command -v "$1" >/dev/null 2>&1; }

usage() {
    cat <<HELP
Usage: ./install.sh [options]
  --yes                    do not ask questions (skips the optional downloads and keys)
  --no-system              do not install system packages (no sudo)
  --searxng-url URL        save the SearXNG address in .env
  --gmail-credentials FILE copy your Google "Desktop app" JSON file
  -h, --help               show this help
HELP
}

while [ $# -gt 0 ]; do
    case "$1" in
        --yes) YES=1 ;;
        --no-system) SYSTEM=0 ;;
        --searxng-url) SEARXNG="${2:?--searxng-url needs a value}"; shift ;;
        --gmail-credentials) CREDENTIALS="${2:?--gmail-credentials needs a file}"; shift ;;
        -h|--help) usage; exit 0 ;;
        *) usage; die "Unknown option: $1" ;;
    esac
    shift
done

[ "$(id -u)" -ne 0 ] || die "Run as your normal user, not with sudo. It asks for sudo only when needed."

interactive() { [ "$YES" -eq 0 ] && [ -t 0 ]; }
ask() {  # ask "question" -> true for yes (default no)
    interactive || return 1
    local reply
    read -r -p "$1 [y/N] " reply || return 1
    [[ "$reply" =~ ^[Yy] ]]
}

# ── 1. system packages ────────────────────────────────
DISTRO=unknown
if [ -r /etc/os-release ]; then
    IDS="$( . /etc/os-release; echo "${ID:-} ${ID_LIKE:-}" )"
    case " $IDS " in
        *" arch "*) DISTRO=arch ;;
        *" ubuntu "*|*" debian "*) DISTRO=debian ;;
    esac
fi

if [ "$SYSTEM" -eq 1 ]; then
    say "Installing system packages ($DISTRO)"
    case "$DISTRO" in
        arch)
            pkgs=(python gcc xcb-util-cursor libxkbcommon-x11 xdg-utils)
            have cargo || pkgs+=(rust)
            sudo pacman -S --needed $([ "$YES" -eq 1 ] && echo --noconfirm) "${pkgs[@]}"
            ;;
        debian)
            pkgs=(python3 python3-venv build-essential xdg-utils libegl1 libgl1 libfontconfig1 libdbus-1-3
                  libxkbcommon-x11-0 libxcb-cursor0 libxcb-icccm4 libxcb-keysyms1 libxcb-shape0
                  libxcb-xinerama0 libxcb-render-util0 libxcb-image0)
            sudo apt-get update
            sudo apt-get install $([ "$YES" -eq 1 ] && echo -y) "${pkgs[@]}"
            if ! have cargo; then
                sudo apt-get install $([ "$YES" -eq 1 ] && echo -y) rustup \
                    || die "Could not install rustup. Get it from https://rustup.rs and run ./install.sh again."
            fi
            ;;
        *) warn "Unknown distribution. Install Python 3.10+, Rust $MIN_RUST+ and a C compiler yourself." ;;
    esac
fi

[ -f "$HOME/.cargo/env" ] && . "$HOME/.cargo/env"
have python3 || die "Python 3 is missing."
python3 -c 'import sys; sys.exit(sys.version_info < (3, 10))' || die "Python 3.10 or newer is required."

rust_ok() {
    local v
    v="$(rustc --version 2>/dev/null | awk '{print $2}')" || return 1
    [ -n "$v" ] && [ "$(printf '%s\n%s\n' "$MIN_RUST" "$v" | sort -V | head -1)" = "$MIN_RUST" ]
}
if ! rust_ok; then
    if have rustup; then
        say "Getting a current Rust toolchain with rustup"
        rustup default stable
        rust_ok || rustup update stable
    fi
    rust_ok || die "Rust $MIN_RUST or newer is required. Install rustup (https://rustup.rs), then run ./install.sh again."
fi

# ── 2. build and copy ─────────────────────────────────
say "Building the Rust engine (the first time takes a few minutes)"
cargo build --release --locked --manifest-path "$SRC/engine/Cargo.toml" --target-dir "$SRC/engine/target"

version_of() { sed -n 's/^__version__ = "\(.*\)"/\1/p' "$1/ollama_desktop/__init__.py" 2>/dev/null; }
if [ -d "$APP/ollama_desktop" ]; then
    say "Updating $(version_of "$APP") -> $(version_of "$SRC") (your settings are kept)"
    # close a running copy so the new version is what opens next
    pkill -f "^$APP/.venv/bin/python -m ollama_desktop" 2>/dev/null || true
else
    say "Installing the app to $APP"
fi
mkdir -p "$APP/bin" "$BIN" "$DATA/applications" "$ICONS/scalable/apps" "$ICONS/256x256/apps"
rm -rf "$APP/ollama_desktop" "$APP/hulk" "$APP/assets"
cp -r "$SRC/ollama_desktop" "$SRC/hulk" "$SRC/assets" "$APP/"
find "$APP/ollama_desktop" "$APP/hulk" -name __pycache__ -prune -exec rm -rf {} +
cp "$SRC/requirements.txt" "$SRC/.env.example" "$SRC/uninstall.sh" "$SRC/searxng.sh" "$APP/"
chmod +x "$APP/uninstall.sh" "$APP/searxng.sh"
install -m 755 "$SRC/engine/target/release/ollama-engine" "$APP/bin/ollama-engine"

say "Installing Python packages (Qt is about 100 MB)"
# A system upgrade can leave the venv pointing at a removed Python: rebuild it then.
"$APP/.venv/bin/python" -c 'import pip' 2>/dev/null || { rm -rf "$APP/.venv"; python3 -m venv "$APP/.venv"; }
"$APP/.venv/bin/python" -m pip install -q --disable-pip-version-check -r "$APP/requirements.txt"

# ── 3. settings (.env), web search and Gmail ──────────
say "Setting up $CONFIG"
mkdir -p "$CONFIG"
chmod 700 "$CONFIG"
# Bring over settings from the web version if they sit next to this script
for name in .env credentials.json token.json; do
    if [ -f "$SRC/$name" ] && [ ! -f "$CONFIG/$name" ]; then
        cp "$SRC/$name" "$CONFIG/$name"
        echo "Imported $name"
    fi
done
[ -f "$CONFIG/.env" ] || cp "$SRC/.env.example" "$CONFIG/.env"
chmod 600 "$CONFIG"/.env
for name in credentials.json token.json; do
    [ ! -f "$CONFIG/$name" ] || chmod 600 "$CONFIG/$name"
done

set_env() {  # set_env KEY VALUE (value travels in the environment, not on a command line)
    KEY="$1" VALUE="$2" python3 - "$CONFIG/.env" <<'PY'
import os, sys
path, key = sys.argv[1], os.environ["KEY"]
lines = [l for l in open(path).read().splitlines() if not l.startswith(key + "=")]
lines.append(f"{key}={os.environ['VALUE']}")
open(path, "w").write("\n".join(lines) + "\n")
PY
}

if [ -n "$SEARXNG" ]; then
    if [[ "$SEARXNG" =~ ^https?://[^[:space:]]+$ ]]; then
        set_env SEARXNG_URL "${SEARXNG%/}"
        echo "SearXNG address saved."
    else
        warn "The address must start with http:// or https://. Use /connectweb in the app."
    fi
elif ask "Start a local SearXNG for free web search (needs Docker or Podman)?"; then
    bash "$SRC/searxng.sh" || warn "SearXNG did not start. See /webhelp in the app."
fi

if [ -z "$CREDENTIALS" ] && interactive && [ ! -f "$CONFIG/credentials.json" ]; then
    echo "Gmail (optional). You need a Google 'Desktop app' JSON file; /gmailhelp in the app explains it."
    read -r -e -p "Path to the JSON file, or press Enter to skip: " CREDENTIALS || CREDENTIALS=""
    CREDENTIALS="${CREDENTIALS/#\~/$HOME}"
fi
if [ -n "$CREDENTIALS" ]; then
    PYTHONPATH="$APP" "$APP/.venv/bin/python" -c '
import sys
from ollama_desktop import settings
settings.prepare()
settings.save_gmail_credentials(sys.argv[1])
print("Gmail credentials saved. Sign in from the app: mail button, option 1.")
' "$(readlink -f "$CREDENTIALS")" || warn "Gmail credentials were not saved. Use /gmailconnect in the app."
fi

# ── 4. launcher, icon, menu and desktop entry ─────────
say "Creating the launcher and icons"
cat > "$BIN/ollama-desktop" <<LAUNCHER
#!/usr/bin/env bash
APP=$(printf '%q' "$APP")
cd "\$APP" || exit 1
[ "\${1:-}" != "--cli" ] || exec "\$APP/.venv/bin/python" -m hulk.cli
if [ -t 2 ]; then
    exec "\$APP/.venv/bin/python" -m ollama_desktop
fi
# Started from the menu: keep messages for troubleshooting
mkdir -p $(printf '%q' "$CONFIG")
exec "\$APP/.venv/bin/python" -m ollama_desktop >$(printf '%q' "$CONFIG/app.log") 2>&1
LAUNCHER
chmod +x "$BIN/ollama-desktop"

cp "$APP/assets/ollama-desktop.svg" "$ICONS/scalable/apps/ollama-desktop.svg"
QT_QPA_PLATFORM=offscreen "$APP/.venv/bin/python" - "$APP/assets/ollama-desktop.svg" "$ICONS/256x256/apps/ollama-desktop.png" <<'PY' \
    || warn "Could not make the PNG icon (the SVG icon is installed)."
import sys
from PySide6.QtCore import Qt
from PySide6.QtGui import QGuiApplication, QImage, QPainter
from PySide6.QtSvg import QSvgRenderer
app = QGuiApplication([])
image = QImage(256, 256, QImage.Format_ARGB32)
image.fill(Qt.transparent)
painter = QPainter(image)
QSvgRenderer(sys.argv[1]).render(painter)
painter.end()
sys.exit(0 if image.save(sys.argv[2]) else 1)
PY

cat > "$ENTRY" <<DESKTOP
[Desktop Entry]
Type=Application
Name=OLLAMA
Comment=Local AI chat with Ollama, documents, web search and Gmail
Exec="$BIN/ollama-desktop"
Icon=ollama-desktop
Terminal=false
Categories=Utility;Development;
Keywords=ai;chat;llm;ollama;
StartupWMClass=ollama-desktop
DESKTOP
chmod 644 "$ENTRY"

DESKTOP_DIR="$(xdg-user-dir DESKTOP 2>/dev/null || echo "$HOME/Desktop")"
if [ -d "$DESKTOP_DIR" ] && [ "$DESKTOP_DIR" != "$HOME" ]; then
    cp "$ENTRY" "$DESKTOP_DIR/ollama-desktop.desktop"
    chmod 755 "$DESKTOP_DIR/ollama-desktop.desktop"
    have gio && gio set "$DESKTOP_DIR/ollama-desktop.desktop" metadata::trusted true 2>/dev/null || true
    echo "Desktop icon: $DESKTOP_DIR/ollama-desktop.desktop"
fi
have update-desktop-database && update-desktop-database "$DATA/applications" >/dev/null 2>&1 || true
have gtk-update-icon-cache && gtk-update-icon-cache -f -t "$ICONS" >/dev/null 2>&1 || true
have kbuildsycoca6 && kbuildsycoca6 >/dev/null 2>&1 || true

# ── 5. Ollama and a model ─────────────────────────────
if ! have ollama; then
    warn "Ollama is not installed."
    if [ "$DISTRO" = arch ] && [ "$SYSTEM" -eq 1 ] && ask "Install it with pacman?"; then
        sudo pacman -S --needed ollama || warn "Ollama install failed."
    elif [ "$SYSTEM" -eq 1 ] && ask "Install it with the official script from ollama.com?"; then
        { have curl && curl -fsSL https://ollama.com/install.sh | sh; } || warn "Ollama install failed."
    else
        echo "    Arch:   sudo pacman -S ollama"
        echo "    Ubuntu: https://ollama.com/download/linux"
    fi
fi
if have ollama; then
    if ! ollama list >/dev/null 2>&1 && ask "Start the Ollama service now?"; then
        sudo systemctl enable --now ollama && sleep 3 || warn "Could not start it. Try: ollama serve"
    fi
    MODEL="$(sed -n 's/^OLLAMA_MODEL=//p' "$CONFIG/.env" | tail -1)"
    MODEL="${MODEL:-qwen2.5:1.5b}"
    if ollama list >/dev/null 2>&1 && ! ollama list | awk '{print $1}' | grep -qxF "$MODEL" \
            && ask "Download the chat model $MODEL (about 1 GB)?"; then
        ollama pull "$MODEL" || warn "Download failed. Try later: ollama pull $MODEL"
    fi
fi

say "Done. Open OLLAMA from the app menu or desktop icon, or run: ollama-desktop"
case ":$PATH:" in
    *":$BIN:"*) ;;
    *) echo "    ($BIN is not in PATH, so in a terminal use: $BIN/ollama-desktop)" ;;
esac
