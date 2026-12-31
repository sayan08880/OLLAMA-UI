# OLLAMA UI

**A local AI workspace powered by [Ollama](https://ollama.com) — available as a native Linux desktop app, a browser-based web app, and a native Windows desktop app.**

Chat with local language models, analyse documents with Retrieval-Augmented Generation (RAG), search the web, and optionally connect Gmail. Choose the version that best fits your operating system and workflow.

![OLLAMA UI](IMG/V2.png)

[![GitHub](https://img.shields.io/badge/GitHub-Repository-181717?logo=github)](https://github.com/sayan08880/OLLAMA-UI)
[![Ollama](https://img.shields.io/badge/AI-Ollama-black)](https://ollama.com)
[![License](https://img.shields.io/badge/License-See%20Repository-blue)](#license)

---

## Contents

- [Choose your version](#choose-your-version)
- [Feature overview](#feature-overview)
- [How the application works](#how-the-application-works)
- [Requirements](#requirements)
- [Linux desktop installation](#1-linux-desktop-native-qt-app)
- [Web application installation](#2-web-application-browser-based)
- [Windows desktop installation](#3-windows-desktop-native-qt-app)
- [Models and configuration](#models-and-configuration)
- [Document analysis and RAG](#document-analysis-and-rag)
- [Optional integrations](#optional-integrations)
- [Keyboard shortcuts and commands](#keyboard-shortcuts-and-commands)
- [Troubleshooting](#troubleshooting)
- [Privacy and security](#privacy-and-security)
- [Project structure](#project-structure)

## Choose your version

This repository contains three independently installable applications. The Linux and Windows desktop editions use a native Qt interface. The Web edition runs in your browser and uses a local Node.js server.

| Version | Folder | Interface | Start / install file |
|---|---|---|---|
| Linux Desktop | `OLLAMA-DEKSTROP-LINUX/` | Native Qt (PySide6) | `install.sh` |
| Web | `OLLAMA-DEKSTROP-WEB/` | Browser | `start.sh` on Linux; manual commands on Windows |
| Windows Desktop | `OLLAMA-DEKSTROP-WINDOWS/` | Native Qt (PySide6) | `install.bat` |

### Linux Desktop

- Native desktop window. No browser, Node.js server, or web UI is required.
- Python / PySide6 provides the graphical interface.
- A Rust engine handles chat streaming, document retrieval, and web search.
- Installs an application launcher and desktop-menu entry.
- Includes a terminal interface option.

### Web

- Opens in a modern browser at `http://127.0.0.1:5000` by default.
- Node.js serves the interface and coordinates the Rust API and Python worker.
- Useful when you prefer a browser interface or want to use the UI from your local browser.
- Linux and Windows can run the web project, but the checked-in automatic launcher is `start.sh`; Windows setup is performed with the manual commands below.

### Windows Desktop

- Native Qt desktop window; it is not the browser-based Web edition.
- Uses the same desktop application features as the Linux Qt edition.
- `install.bat` builds the Rust engine, creates a Python virtual environment, installs dependencies, and creates Desktop and Start Menu shortcuts.
- The installer attempts to build a standalone `OLLAMA.exe` with PyInstaller. If that step is unavailable or fails, the Python launcher is still provided.

## Feature overview

| Feature | Linux Desktop | Web | Windows Desktop |
|---|:---:|:---:|:---:|
| Local Ollama chat | Yes | Yes | Yes |
| Streaming responses | Yes | Yes | Yes |
| Document analysis (RAG) | Yes | Yes | Yes |
| PDF / DOCX / text / code files | Yes | Yes | Yes |
| Optional semantic retrieval | Yes | Yes | Yes |
| Web search | SearXNG | Tavily | SearXNG |
| Optional Gmail integration | Yes | Yes | Yes |
| Native desktop window | Yes | No | Yes |
| Runs in a browser | No | Yes | No |
| Node.js web server required | No | Yes | No |
| Installer | Shell script | Shell script / manual Windows setup | Batch script |

**Important:** All three versions use Ollama for local model inference. The desktop editions use SearXNG for optional web search; the Web edition is configured for Tavily. These integrations have different setup steps and are not interchangeable configuration options.

## How the application works

### Desktop editions (Linux and Windows)

```text
          Native Qt interface (PySide6)
                     |
                     v
              Python application
                     |
                     v
               Rust engine
              /     |      \
             v      v       v
         Ollama   RAG     Web search
        (models) (files)  (SearXNG)
                     |
                     v
              Optional Gmail
```

The desktop app communicates with its Rust engine through a local process pipe. It does not need the Node.js web server.

### Web edition

```text
             Browser interface
                     |
                     v
                Node.js
               /       \
              v         v
          Rust API   Python worker
          /    \       /      \
         v      v     v        v
      Ollama   RAG  PDF/DOCX  Gmail
                |
                v
             Tavily
          (web search)
```

Ollama runs as a separate local service. The application sends model requests to the Ollama server configured by `OLLAMA_URL`.

## Requirements

### Shared requirement

- [Ollama](https://ollama.com/download) installed and running.
- At least one Ollama chat model downloaded.
- Internet access for the initial installation and dependency downloads.

### Linux Desktop

- Arch Linux, Ubuntu, Debian, or a compatible distribution.
- Python 3.10 or newer.
- Rust 1.89 or newer and Cargo.
- A C compiler / build tools.
- The installer handles system packages for Arch and Debian/Ubuntu families. Other distributions may need manual dependency installation.

### Web

- Node.js 20 or newer.
- Rust and Cargo.
- Python 3.10 or newer, with venv and pip support.
- Git (or download the repository ZIP).

### Windows Desktop

- Windows 10 or Windows 11.
- Python 3.11 or newer; enable **Add Python to PATH** during installation.
- Rust from [rustup.rs](https://rustup.rs).
- Ollama for Windows.
- A working Rust MSVC build toolchain. If Rust reports a missing linker or C++ build tools, install the Visual Studio Build Tools C++ workload.

---

## 1. Linux Desktop (Native Qt App)

The Linux edition is a native application. It does not open a browser or start a Node.js server.

### Step 1 — Install Ollama

Install Ollama using its [official Linux instructions](https://ollama.com/download/linux). On systems where Ollama is installed as a systemd service, start it with:

```bash
sudo systemctl enable --now ollama
```

### Step 2 — Download the project

Clone the repository:

```bash
git clone https://github.com/sayan08880/OLLAMA-UI.git
cd OLLAMA-UI/OLLAMA-DEKSTROP-LINUX
```

Or download the repository ZIP from GitHub and open the extracted `OLLAMA-DEKSTROP-LINUX` folder.

### Step 3 — Run the installer

```bash
chmod +x install.sh
./install.sh
```

**Do not run the installer with `sudo`.** It requests administrator permission only when system packages need to be installed.

The installer:

1. Detects Arch Linux or Debian/Ubuntu.
2. Installs the required system packages when supported.
3. Checks Python and Rust.
4. Builds the Rust engine.
5. Installs the Python dependencies, including PySide6.
6. Creates the application launcher, icon, and desktop-menu entry.
7. Creates the application configuration if it does not already exist.

After installation, open **OLLAMA** from your application menu or desktop icon. You can also launch it from a terminal:

```bash
ollama-desktop
```

If you use GNOME and the desktop icon is not trusted yet, right-click it and select **Allow Launching**.

### Installer options

```bash
# Run without interactive questions (skips optional downloads and keys)
./install.sh --yes

# Do not install system packages; use dependencies already installed
./install.sh --no-system

# Save a SearXNG server address
./install.sh --searxng-url http://localhost:8888

# Import a Google Desktop OAuth credentials file
./install.sh --gmail-credentials ~/Downloads/client_secret.json
```

### Update

Download or extract the newer project version and run `./install.sh` again. Your existing configuration and Gmail sign-in are kept.

### Uninstall

```bash
./uninstall.sh
```

To also remove application settings, keys, and Gmail sign-in data:

```bash
./uninstall.sh --purge
```

The uninstaller leaves Ollama, downloaded models, and system packages installed.

---

## 2. Web Application (Browser-Based)

The Web edition is a locally hosted web application. It is **not a public cloud-hosted service**. The browser is the interface, while Node.js, Rust, Python, and Ollama run on the computer hosting the app.

### Linux installation

#### Step 1 — Install dependencies

**Arch Linux:**

```bash
sudo pacman -S --needed nodejs rust python python-pip ollama git
sudo systemctl enable --now ollama
```

For Ubuntu/Debian, install Node.js 20+, Rust/Cargo, Python 3.10+, pip, and Python venv support. Install Ollama using the [official Linux instructions](https://ollama.com/download/linux).

#### Step 2 — Download a model

```bash
ollama pull qwen2.5:1.5b
```

Optional model for semantic document retrieval:

```bash
ollama pull nomic-embed-text
```

#### Step 3 — Start the Web app

```bash
git clone https://github.com/sayan08880/OLLAMA-UI.git
cd OLLAMA-UI/OLLAMA-DEKSTROP-WEB
chmod +x start.sh
./start.sh
```

On the first run, the launcher builds the Rust API, creates a Python virtual environment, installs Python dependencies, and creates `.env` from `.env.example` if needed. The first Rust build and dependency installation require internet access.

Open:

**http://127.0.0.1:5000**

Keep the terminal open while using the app. Press `Ctrl + C` to stop the server.

### Windows installation (Web edition)

The Web folder currently provides `start.sh`, not a Windows `.bat` launcher. To run this edition on Windows, install:

- [Ollama for Windows](https://ollama.com/download/windows)
- [Node.js 20+](https://nodejs.org/)
- [Python 3.10+](https://www.python.org/downloads/)
- [Rust](https://rustup.rs)

Then open PowerShell in the `OLLAMA-DEKSTROP-WEB` folder and run:

```powershell
py -3 -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
cargo build --release --manifest-path rust-api/Cargo.toml
Copy-Item .env.example .env
node server.js
```

If `.env` already exists, do not overwrite it with the copy command. Open **http://127.0.0.1:5000** in your browser. Keep the terminal open.

### Web version notes

- The default server address is `127.0.0.1`, intended for access from the same computer.
- The default port is `5000` unless changed in the environment configuration.
- The Web edition uses Tavily for optional web search.
- Use `npm test` from the Web project folder to run the Rust engine tests.

---

## 3. Windows Desktop (Native Qt App)

The Windows edition is a native Qt application, not the browser-based Web edition.

### Step 1 — Install the requirements

1. Install [Python 3.11+](https://www.python.org/downloads/). During setup, select **Add python.exe to PATH**.
2. Install [Rust](https://rustup.rs).
3. Install [Ollama for Windows](https://ollama.com/download/windows).
4. If the Rust build needs it, install the Visual Studio Build Tools with the C++ workload.

Open a new Command Prompt and check:

```bat
python --version
cargo --version
ollama --version
```

### Step 2 — Download the project

```bat
git clone https://github.com/sayan08880/OLLAMA-UI.git
cd OLLAMA-UI\OLLAMA-DEKSTROP-WINDOWS
```

You can also download the ZIP and open the extracted `OLLAMA-DEKSTROP-WINDOWS` folder.

### Step 3 — Install

Double-click:

```bat
install.bat
```

Or run it from Command Prompt:

```bat
install.bat
```

The installer builds the Rust engine, copies the app files, creates a Python virtual environment, installs PySide6 and other Python dependencies, and creates Desktop and Start Menu shortcuts. It also attempts to package the app as a standalone `OLLAMA.exe` using PyInstaller. If packaging fails, the Python-based launcher remains available.

### Step 4 — Launch

Open **OLLAMA** from the Desktop or Start Menu shortcut.

The installer also creates this launcher:

```text
%LOCALAPPDATA%\ollama-desktop\bin\ollama-desktop.bat
```

The configuration is stored at:

```text
%LOCALAPPDATA%\ollama-desktop\.env
```

### Update and uninstall

To update, download the newer project version and run `install.bat` again. Existing settings and Gmail sign-in are kept.

To uninstall, run:

```bat
uninstall.bat
```

The uninstaller can optionally remove the configuration and Gmail token too.

---

## Models and configuration

Ollama is the model runtime. Install or download models separately from the OLLAMA UI application.

### Recommended starter models

```bash
# Chat model
ollama pull qwen2.5:1.5b

# Optional embedding model for semantic document retrieval
ollama pull nomic-embed-text

# List installed models
ollama list

# Check models currently loaded by Ollama
ollama ps
```

The commands are the same in Windows Command Prompt or PowerShell if Ollama is installed and available on PATH.

The default chat model in the example configuration is `qwen2.5:1.5b`. You can select another model by changing `OLLAMA_MODEL` in the relevant `.env` file.

### Configuration locations

| Version | Configuration location |
|---|---|
| Linux Desktop | `~/.config/ollama-desktop/.env` |
| Windows Desktop | `%LOCALAPPDATA%\ollama-desktop\.env` |
| Web | `OLLAMA-DEKSTROP-WEB/.env` |

### Common settings

| Variable | Default | Purpose |
|---|---|---|
| `OLLAMA_URL` | `http://localhost:11434` | Ollama server address |
| `OLLAMA_MODEL` | `qwen2.5:1.5b` | Chat model |
| `EMBED_MODEL` | `nomic-embed-text` | Embedding model |
| `RAG_CHARS` | `3000` | Amount of document text used for retrieval |
| `SEMANTIC_SEARCH` | `0` | Set to `1` to enable semantic retrieval |
| `SEARXNG_URL` | `http://localhost:8888` | SearXNG address (desktop editions) |
| `TAVILY_API_KEY` | Empty | Tavily API key (Web edition) |
| `GMAIL_CLIENT_FILE` | `credentials.json` | Google OAuth credentials file |
| `GMAIL_TOKEN_FILE` | `token.json` | Saved Gmail sign-in token |
| `GMAIL_MAX_READ` | `5` | Maximum Gmail items read |

The exact variables available depend on the edition. Use the `.env.example` inside the relevant version folder as the source of truth. Restart the application after editing its configuration.

---

## Document analysis and RAG

All three editions support document-based questions using Retrieval-Augmented Generation (RAG).

1. Attach a supported document using the attachment button, file picker, or drag and drop where available.
2. The application extracts text and divides it into smaller sections.
3. It searches for relevant sections.
4. The selected context is sent to your local Ollama model with your question.

### Supported files

- PDF
- DOCX
- Plain text
- Markdown
- Supported source-code files

**Maximum upload size in the Web edition: 16 MB.** The desktop edition documentation also describes a 16 MB document limit.

### Retrieval modes

- **Keyword retrieval:** Default mode. Finds relevant text using words and terms from the question.
- **Semantic retrieval:** Optional meaning-based retrieval using the `nomic-embed-text` embedding model. Set `SEMANTIC_SEARCH=1` and download the embedding model first.

### Current limitations

- Scanned or image-only PDFs are not supported because OCR is not included.
- Uploaded document text is held in memory by the Web app; upload the document again after restarting the server.
- Long-document summary questions may sample sections rather than process every page, so summaries are not guaranteed to be exhaustive.
- Semantic retrieval may use more memory and take longer than keyword retrieval.

---

## Optional integrations

### Web search

**Linux and Windows Desktop — SearXNG**

The desktop editions use SearXNG for web search. It is free and does not require a Tavily API key. Docker or Podman is needed to run the supplied local SearXNG helper.

From the Linux Desktop project folder:

```bash
./searxng.sh
```

Stop it with:

```bash
./searxng.sh stop
```

The helper starts SearXNG at `http://localhost:8888`. Then type `/connectweb` in the desktop app.

**Web edition — Tavily**

The Web edition uses Tavily. Get an API key from [Tavily](https://tavily.com/) and connect it using `/webconnect`, or set `TAVILY_API_KEY` in the Web edition's `.env` file. Use `/webhelp` in the chat for guidance.

### Gmail

Gmail is optional in all editions. It uses Google OAuth credentials.

- Type `/gmailhelp` for setup instructions.
- Type `/gmailconnect` to select credentials and connect your account.
- Review the permissions requested by Google during sign-in.

The desktop documentation states that Gmail sign-in opens a browser for Google's OAuth flow. The app can read and analyse Gmail content and generate drafts; it does not send email for you. Review any generated draft yourself.

---

## Keyboard shortcuts and commands

### Keyboard shortcuts

| Shortcut | Action |
|---|---|
| `Ctrl + Shift + N` | Start a new chat |
| `Ctrl + L` | Clear the current chat |
| `Enter` | Send a message (desktop) |
| `Shift + Enter` | Insert a new line (desktop) |
| `Esc` | Stop generation (desktop) |
| `Ctrl + O` | Open a document (desktop) |

### Chat commands

| Command | Purpose |
|---|---|
| `/help` | List available commands |
| `/webhelp` | Show web-search setup help |
| `/webconnect` | Connect Tavily in the Web edition |
| `/connectweb` | Connect SearXNG in the Desktop editions |
| `/gmailhelp` | Show Gmail OAuth setup help |
| `/gmailconnect` | Connect Gmail |

Some commands are edition-specific. If a command is not available in your edition, use the relevant integration instructions above.

---

## Troubleshooting

### OLLAMA UI cannot connect to Ollama

- Make sure the Ollama application or service is running.
- Run `ollama list` to confirm that a model is installed.
- Check `OLLAMA_URL` in the correct `.env` file. The usual local address is `http://localhost:11434`.
- Try `ollama ps` to see whether a model is loaded.

### The app does not start

- Confirm that all requirements for the selected edition are installed.
- Keep the terminal open and read the error printed by the launcher.
- For the Web edition, check whether port `5000` is already being used.
- For desktop editions, check Python, Rust, and the Rust build toolchain.

### Rust engine build fails

- Confirm that Rust and Cargo are installed.
- The Linux Desktop installer requires Rust 1.89 or newer.
- On Windows, check that the MSVC C++ build tools are installed.
- Keep internet access available for the first build so Cargo can download dependencies.

### Python dependency installation fails

- Confirm that the installed Python version meets the requirements for the selected edition.
- On Linux, make sure Python venv support is installed.
- On Windows, confirm Python was added to PATH.
- Retry the installer after fixing the missing dependency.

### Responses are slow

- Model speed depends on the model size, CPU/GPU, available memory, and prompt length.
- Try a smaller model if your computer has limited RAM.
- Check model placement and memory use with `ollama ps`.
- Reduce `RAG_CHARS` if document context is making prompts large.
- Semantic retrieval may take longer than keyword retrieval.

---

## Privacy and security

- Local chat inference is handled by your Ollama server. The app does not require a hosted AI API for ordinary local chat.
- Optional web search requires internet access. The Web edition's Tavily integration uses an API key; desktop SearXNG is a separate local integration.
- Gmail requires Google OAuth and access to the permissions you approve.
- The Web server is intended for local access at `127.0.0.1`. Do not expose it to the public internet without adding authentication and appropriate security controls.
- Never commit or share `.env`, `credentials.json`, or `token.json`.
- Keep API keys and OAuth credentials private.
- Review generated Gmail drafts before using them.

## Project structure

```text
OLLAMA-UI/
├── IMG/                         # Screenshots and project images
├── OLLAMA-DEKSTROP-LINUX/       # Native Linux Qt desktop app
│   ├── ollama_desktop/          # PySide6 desktop interface
│   ├── engine/                  # Rust chat and retrieval engine
│   ├── hulk/                    # Gmail integration and CLI
│   ├── assets/                  # Desktop icons and assets
│   ├── install.sh               # Linux installer
│   ├── uninstall.sh             # Linux uninstaller
│   ├── searxng.sh               # Local SearXNG helper
│   └── requirements.txt         # Python dependencies
├── OLLAMA-DEKSTROP-WEB/         # Browser-based local web app
│   ├── rust-api/                # Rust API
│   ├── static/                  # Browser CSS and JavaScript
│   ├── templates/               # Web interface templates
│   ├── lib/                     # Node.js helper modules
│   ├── hulk/                    # Gmail integration and CLI
│   ├── server.js                # Node.js server
│   ├── worker.py                # Python worker
│   ├── start.sh                 # Linux Web launcher
│   └── package.json             # Node.js project metadata
└── OLLAMA-DEKSTROP-WINDOWS/     # Native Windows Qt desktop app
    ├── ollama_desktop/          # PySide6 desktop interface
    ├── engine/                  # Rust chat and retrieval engine
    ├── hulk/                    # Gmail integration and CLI
    ├── assets/                  # Windows icons and assets
    ├── install.bat              # Windows installer
    ├── uninstall.bat            # Windows uninstaller
    └── README-WINDOWS.md        # Windows-specific instructions
```

## Tests

Run the Web edition's Rust engine tests from its folder:

```bash
npm test
```

For the Linux Desktop Rust engine:

```bash
cargo test --release --manifest-path engine/Cargo.toml
```

## License

Check the repository for the current license and usage terms.

---

**Project repository:** [github.com/sayan08880/OLLAMA-UI](https://github.com/sayan08880/OLLAMA-UI)
