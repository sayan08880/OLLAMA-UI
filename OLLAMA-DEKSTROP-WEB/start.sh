#!/usr/bin/env bash
# First run creates .venv and installs Python packages; later runs start at once.
cd "$(dirname "$(readlink -f "$0")")" || exit 1

command -v node >/dev/null || { echo "Node.js is missing. Arch: sudo pacman -S nodejs"; exit 1; }
node -e 'process.exit(parseInt(process.versions.node) >= 20 ? 0 : 1)' || { echo "Node.js 20 or newer is required."; exit 1; }
command -v python3 >/dev/null || { echo "Python 3 is missing."; exit 1; }
command -v cargo >/dev/null || { echo "Rust is missing. Arch: sudo pacman -S rust"; exit 1; }

# Builds the Rust API. The first build takes a few minutes; later it finishes at once.
cargo build --release --manifest-path rust-api/Cargo.toml --target-dir rust-api/target || exit 1

[ -x .venv/bin/python ] || python3 -m venv .venv || exit 1
if ! cmp -s requirements.txt .venv/installed-requirements.txt; then
    echo "Installing Python packages..."
    .venv/bin/python -m pip install -q -r requirements.txt || exit 1
    cp requirements.txt .venv/installed-requirements.txt
fi
[ -f .env ] || { cp .env.example .env && chmod 600 .env; }

APP_PORT=$(sed -n 's/^PORT=\([0-9]*\).*/\1/p' .env | tail -1)
URL="http://127.0.0.1:${APP_PORT:-${PORT:-5000}}"
( for _ in $(seq 60); do
      curl -fs "$URL" >/dev/null 2>&1 && { xdg-open "$URL" >/dev/null 2>&1; break; }
      sleep 0.5
  done ) &
exec node server.js
