#!/usr/bin/env bash
# Runs a private SearXNG (free web search) on http://localhost:8888
#   ./searxng.sh         start
#   ./searxng.sh stop    stop and remove the container
set -euo pipefail

NAME=ollama-searxng
PORT="${SEARXNG_PORT:-8888}"
CONF="${XDG_CONFIG_HOME:-$HOME/.config}/ollama-desktop/searxng"

if command -v docker >/dev/null 2>&1; then
    RUN=(docker)
    docker info >/dev/null 2>&1 || RUN=(sudo docker)
    "${RUN[@]}" info >/dev/null 2>&1 || { echo "Docker is not running: sudo systemctl enable --now docker" >&2; exit 1; }
elif command -v podman >/dev/null 2>&1; then
    RUN=(podman)
else
    echo "Install Docker first. Arch: sudo pacman -S docker   Ubuntu: sudo apt install docker.io" >&2
    exit 1
fi

"${RUN[@]}" rm -f "$NAME" >/dev/null 2>&1 || true
if [ "${1:-}" = stop ]; then
    echo "SearXNG stopped."
    exit 0
fi

mkdir -p "$CONF"
if [ ! -f "$CONF/settings.yml" ]; then
    SECRET="$(od -An -N32 -tx1 /dev/urandom | tr -d ' \n')"
    cat > "$CONF/settings.yml" <<YML
use_default_settings: true
server:
  secret_key: "$SECRET"
  limiter: false
search:
  formats:
    - html
    - json
YML
fi

"${RUN[@]}" run -d --name "$NAME" --restart unless-stopped \
    -p "127.0.0.1:$PORT:8080" -v "$CONF:/etc/searxng" \
    docker.io/searxng/searxng:latest >/dev/null

echo "Waiting for SearXNG..."
for _ in $(seq 60); do
    if python3 -c "import urllib.request as u; u.urlopen('http://127.0.0.1:$PORT/', timeout=2)" 2>/dev/null; then
        echo "Ready: http://localhost:$PORT  -> now type /connectweb in the app."
        exit 0
    fi
    sleep 2
done
echo "It did not answer. Check the log: ${RUN[*]} logs $NAME" >&2
exit 1
