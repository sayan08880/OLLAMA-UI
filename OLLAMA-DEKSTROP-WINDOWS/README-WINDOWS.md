# OLLAMA Desktop — Windows

Same features as the Linux Qt app: local Ollama chat, document RAG, web search, Gmail.

## Requirements

1. **Python 3.11+** — https://www.python.org/downloads/  
   (check “Add python.exe to PATH”)
2. **Rust** (once, to build the engine) — https://rustup.rs  
3. **Ollama** (for the models) — https://ollama.com/download/windows  
4. Visual C++ redistributable is usually already present; if the EXE fails, install the latest from Microsoft.

## Install

```bat
# unzip, then double-click or run from a terminal:
install.bat
```

What it does:

- Builds the Rust chat engine (`ollama-engine.exe`)
- Installs the app under `%LOCALAPPDATA%\ollama-desktop`
- Creates a Python venv and installs PySide6 + deps
- Tries to freeze a standalone **OLLAMA.exe** with PyInstaller
- Places **Desktop** and **Start Menu** shortcuts with the app icon

## Run

- Double-click the **OLLAMA** desktop icon, or  
- `%LOCALAPPDATA%\ollama-desktop\bin\ollama-desktop.bat`, or  
- the frozen EXE at `%LOCALAPPDATA%\ollama-desktop\dist\OLLAMA\OLLAMA.exe`

## Uninstall

```bat
uninstall.bat
```

Optional prompt to also delete Gmail token / `.env`.

## Config

Settings live in:

```
%LOCALAPPDATA%\ollama-desktop\.env
```

Same variables as Linux (`.env.example`). Gmail: put a Google **Desktop app** `credentials.json` there, or use the in-app `/gmailconnect` flow.

## Notes

- First `install.bat` needs an internet connection (pip + crates).
- Re-run `install.bat` to update; your `.env` and Gmail token are kept.
- The frozen EXE still needs the `bin\ollama-engine.exe` next to the collected files (PyInstaller COLLECT layout). The installer places that correctly under `dist\OLLAMA\`.
