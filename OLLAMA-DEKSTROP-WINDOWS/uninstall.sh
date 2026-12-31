#!/usr/bin/env bash
# Removes the OLLAMA desktop app, its menu entry, desktop icon and launcher.
set -euo pipefail

DATA="${XDG_DATA_HOME:-$HOME/.local/share}"
APP="$DATA/ollama-desktop"
CONFIG="${XDG_CONFIG_HOME:-$HOME/.config}/ollama-desktop"
ICONS="$DATA/icons/hicolor"
PURGE=ask

for arg in "$@"; do
    case "$arg" in
        --purge) PURGE=yes ;;
        --keep-settings) PURGE=no ;;
        -h|--help) echo "Usage: ./uninstall.sh [--purge | --keep-settings]"; exit 0 ;;
        *) echo "Unknown option: $arg" >&2; exit 1 ;;
    esac
done
[ "$(id -u)" -ne 0 ] || { echo "Run as your normal user, not with sudo." >&2; exit 1; }

# Close a running copy
pkill -f "^$APP/.venv/bin/python -m ollama_desktop" 2>/dev/null || true

DESKTOP_DIR="$(xdg-user-dir DESKTOP 2>/dev/null || echo "$HOME/Desktop")"
rm -f "$HOME/.local/bin/ollama-desktop" \
      "$DATA/applications/ollama-desktop.desktop" \
      "$DESKTOP_DIR/ollama-desktop.desktop" \
      "$ICONS/scalable/apps/ollama-desktop.svg" \
      "$ICONS/256x256/apps/ollama-desktop.png"

if [ "$PURGE" = ask ]; then
    PURGE=no
    if [ -d "$CONFIG" ] && [ -t 0 ]; then
        read -r -p "Also delete settings, web search settings and Gmail sign-in ($CONFIG)? [y/N] " reply || reply=""
        [[ "$reply" =~ ^[Yy] ]] && PURGE=yes
    fi
fi
[ "$PURGE" = no ] || rm -rf "$CONFIG"
rm -rf "$APP"

command -v update-desktop-database >/dev/null && update-desktop-database "$DATA/applications" >/dev/null 2>&1 || true
command -v gtk-update-icon-cache >/dev/null && gtk-update-icon-cache -f -t "$ICONS" >/dev/null 2>&1 || true
command -v kbuildsycoca6 >/dev/null && kbuildsycoca6 >/dev/null 2>&1 || true

echo "OLLAMA desktop app removed."
[ "$PURGE" = yes ] || [ ! -d "$CONFIG" ] || echo "Settings kept in $CONFIG (delete with: rm -rf \"$CONFIG\")"
echo "Ollama itself and your models were not touched."
