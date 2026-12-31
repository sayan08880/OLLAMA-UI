# OLLAMA Desktop (Qt)

The OLLAMA web UI as a native desktop app for Arch Linux and Ubuntu.
No browser, no Node.js, no local web server.

| Part | Job |
|---|---|
| `ollama_desktop/` | Qt (PySide6) interface, PDF/DOCX text, Gmail |
| `engine/` | Rust: chat streaming, document search, web search (talks to the app over a pipe) |
| `hulk/` | your Gmail code and terminal interface |

## Install and run

```bash
unzip OLLAMA-Desktop.zip
cd OLLAMA-Desktop
./install.sh            # do NOT use sudo; it asks when it needs it
```

Then open **OLLAMA** from the app menu or the desktop icon, or run `ollama-desktop`.
The installer needs internet (system packages, Rust crates, Qt).

Model, if you skipped the question in the installer:

```bash
sudo systemctl enable --now ollama
ollama pull qwen2.5:1.5b
ollama pull nomic-embed-text     # only if you set SEMANTIC_SEARCH=1
```

GNOME on Ubuntu may ask you to right-click the desktop icon and choose **Allow Launching** once.

### Installer options

```bash
./install.sh --searxng-url http://localhost:8888 --gmail-credentials ~/Downloads/client_secret.json
./install.sh --yes          # no questions
./install.sh --no-system    # no sudo, dependencies already installed
```

If `.env`, `credentials.json` or `token.json` from the web version are copied next to `install.sh`,
they are imported (existing desktop settings are never overwritten).

## Web search (SearXNG)

Free, no API key. You need Docker or Podman.

```bash
./searxng.sh          # start on http://localhost:8888 (only this computer can reach it)
./searxng.sh stop     # stop it
```

Then type `/connectweb` in the app.

## Update

Unzip the new version and run `./install.sh` again. It replaces the installed app and keeps
your keys, settings and Gmail sign-in.

## Uninstall

```bash
./uninstall.sh                  # asks whether to delete settings too
./uninstall.sh --purge          # remove everything, including keys and Gmail sign-in
~/.local/share/ollama-desktop/uninstall.sh   # works even if you deleted the project folder
```

Ollama, your models and system packages are left installed.

## Using it

| Feature | How |
|---|---|
| Chat / stop | Enter to send, Shift+Enter new line, Esc or the stop button |
| Documents (PDF, DOCX, code, text, 16 MB) | paperclip, Ctrl+O, or drag and drop |
| Web search (SearXNG, free) | `./searxng.sh`, then `/connectweb`, then the globe button |
| Gmail | `/gmailhelp`, then `/gmailconnect`, then the mail button |
| Status | chip icon (top right) |
| New / clear chat | Ctrl+Shift+N / Ctrl+L |
| Terminal version | `ollama-desktop --cli` |

Like the web version, each question is sent on its own: the model does not remember earlier messages.

Gmail sign-in is the one step that opens your browser, because Google requires it. The app never sends mail.

## Files

| Path | Contents |
|---|---|
| `~/.config/ollama-desktop/.env` | settings (model, Ollama address, SearXNG address); restart the app after editing |
| `~/.config/ollama-desktop/credentials.json`, `token.json` | Gmail |
| `~/.config/ollama-desktop/app.log` | messages from the last menu launch (for troubleshooting) |
| `~/.local/share/ollama-desktop/` | the installed app |

## Run without installing (developers)

```bash
cargo build --release --manifest-path engine/Cargo.toml
python -m venv .venv && .venv/bin/pip install -r requirements.txt
.venv/bin/python -m ollama_desktop
cargo test --release --manifest-path engine/Cargo.toml
```

---

## Windows

See **[README-WINDOWS.md](README-WINDOWS.md)**.

Quick start:

1. Install Python 3.11+ (add to PATH) and Rust (`rustup`).
2. Install Ollama from https://ollama.com/download/windows
3. Run `install.bat` (builds engine, installs app, creates Desktop icon, builds EXE when possible).
4. Uninstall with `uninstall.bat`.
