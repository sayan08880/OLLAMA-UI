# OLLAMA UI

A local AI chat interface powered by [Ollama](https://ollama.com). Run local models from a browser, stream responses, analyse documents with RAG, search the web with Tavily, and optionally connect Gmail.

![Main interface](IMG/V2.png)

## Features

- Local Ollama chat with streaming responses.
- Document analysis (RAG) for PDF, DOCX, text, Markdown and supported source-code files.
- Optional semantic retrieval using an Ollama embedding model.
- Optional Tavily web search.
- Optional Gmail reading, analysis and draft generation.
- Status panel for service health, response times, loaded models, memory and API activity.
- Same browser-based web application on Linux and Windows.

## How it works

| Component | Responsibility |
|---|---|
| `server.js` | Node.js web server, interface routes, uploads and service coordination |
| `rust-api/` | Rust API for chat streaming, document retrieval and web search |
| `worker.py` | Python worker for PDF/DOCX extraction and Gmail |
| `hulk/` | Gmail integration and terminal interface |

The browser talks to the local Node.js server. Node.js starts the Rust API and Python worker when required. Ollama runs separately and serves the language model.

## Requirements

- [Ollama](https://ollama.com/download)
- [Node.js 20+](https://nodejs.org/)
- [Rust and Cargo](https://www.rust-lang.org/tools/install)
- [Python 3.10+](https://www.python.org/downloads/)
- Git (or download the repository ZIP)

The first run needs internet access to download Python packages and Rust dependencies. After setup, local chat and document analysis can run without a cloud AI API. Tavily web search requires internet access.

## Linux

### 1. Install dependencies

**Arch Linux**

```bash
sudo pacman -S --needed nodejs rust python python-pip ollama git
sudo systemctl enable --now ollama
```

**Ubuntu / Debian**

Install Node.js 20+, Rust/Cargo, Python 3.10+, pip and venv support. Install Ollama using its [official Linux instructions](https://ollama.com/download/linux).

```bash
sudo apt update
sudo apt install python3 python3-venv python3-pip git
```

Make sure `node`, `cargo` and `python3` are available in your terminal.

### 2. Download a model

```bash
ollama pull qwen2.5:1.5b
```

Optional model for semantic document search:

```bash
ollama pull nomic-embed-text
```

### 3. Download and start

```bash
git clone https://github.com/sayan08880/OLLAMA-UI.git
cd OLLAMA-UI
chmod +x start.sh
./start.sh
```

You can also download and extract the GitHub ZIP, then run the commands from the project folder. The launcher builds the Rust API, creates the Python virtual environment, installs dependencies and creates `.env` from `.env.example` if needed.

Open [http://127.0.0.1:5000](http://127.0.0.1:5000). Keep the terminal open while using the app. Press `Ctrl + C` to stop it.

## Web version

The web version is self-hosted on your computer; it is not a hosted cloud service.

1. Start Ollama.
2. Start the project with `./start.sh` on Linux or `start.bat` on Windows.
3. Open [http://127.0.0.1:5000](http://127.0.0.1:5000) in a modern browser.
4. Keep the launcher terminal running.

By default, the server is intended for access from the same computer.

## Windows

Windows runs the **same web application and features** as Linux. The Windows launcher is `start.bat`, which performs the setup done by Linux's `start.sh`.

### 1. Install dependencies

Install:

- [Ollama for Windows](https://ollama.com/download/windows)
- [Node.js 20+](https://nodejs.org/)
- [Python 3.10+](https://www.python.org/downloads/) — enable **Add Python to PATH**.
- [Rust](https://www.rust-lang.org/tools/install) with the MSVC toolchain. If prompted, install Visual Studio C++ Build Tools.

Open a new Command Prompt and verify:

```bat
ollama --version
node --version
python --version
cargo --version
```

### 2. Download a model

```bat
ollama pull qwen2.5:1.5b
```

Optional semantic-search model:

```bat
ollama pull nomic-embed-text
```

Make sure the Ollama application/service is running.

### 3. Start OLLAMA UI

1. Download or clone this repository.
2. Open the extracted `OLLAMA-UI` folder.
3. Double-click `start.bat`, or run it from Command Prompt:

```bat
start.bat
```

On the first run, the batch file builds the Rust API, creates `.venv`, installs Python dependencies and creates `.env`. Then it starts the server and opens the browser.

Open [http://127.0.0.1:5000](http://127.0.0.1:5000) if it does not open automatically. Keep the terminal window open. Press `Ctrl + C` to stop the server.

## Configuration

On first launch, the app creates `.env` from `.env.example`. Edit it and restart the app to change settings.

| Setting | Default | Purpose |
|---|---|---|
| `OLLAMA_URL` | `http://localhost:11434` | Ollama server address |
| `OLLAMA_MODEL` | `qwen2.5:1.5b` | Chat model |
| `EMBED_MODEL` | `nomic-embed-text` | Embedding model |
| `RAG_CHARS` | `3000` | Amount of document text used for retrieval |
| `SEMANTIC_SEARCH` | `0` | Set to `1` to enable meaning-based search |
| `TAVILY_API_KEY` | empty | Tavily web-search API key |
| `GMAIL_CLIENT_FILE` | `credentials.json` | Google OAuth desktop credentials |
| `GMAIL_TOKEN_FILE` | `token.json` | Saved Gmail sign-in token |
| `GMAIL_MAX_READ` | `5` | Maximum Gmail items read |

Keep real API keys and credentials in local files. Never commit them.

## Document analysis (RAG)

Attach a supported file (up to **16 MB**) and ask questions about it.

- Files are split into smaller text sections; relevant sections are selected for the model.
- Keyword search is the default.
- Set `SEMANTIC_SEARCH=1` and install `nomic-embed-text` for meaning-based retrieval.

**Limitations:** scanned/image-only PDFs are not supported (no OCR). Uploaded document text is held in memory, so upload again after restarting. Summary-style questions sample sections from long documents and may not cover every part.

## Chat commands

| Command | Purpose |
|---|---|
| `/help` | List available commands |
| `/webhelp` | Explain how to get a Tavily API key |
| `/webconnect` | Add the Tavily key through the chat interface |
| `/gmailhelp` | Explain how to create Google OAuth credentials |
| `/gmailconnect` | Select the credentials file and connect Gmail |

Web search and Gmail are optional.

## Keyboard shortcuts

| Shortcut | Action |
|---|---|
| `Ctrl + Shift + N` | Start a new chat |
| `Ctrl + L` | Clear the current chat |

## Troubleshooting

**The page does not open**
- Confirm the server is still running in the terminal.
- Open `http://127.0.0.1:5000` manually.
- Check whether another application is using port `5000`.

**Ollama is not detected**
- Start the Ollama application/service.
- Run `ollama list` to check installed models.
- Check `OLLAMA_URL` in `.env`.

**Rust build fails**
- Check `cargo --version`.
- On Windows, install the MSVC C++ build tools and restart the terminal.
- Keep an internet connection available for the first build.

**Python setup fails**
- Confirm Python 3.10+ is installed.
- On Linux, install your distribution's Python venv package.
- If the virtual environment is damaged, remove the project's `.venv` folder and run the launcher again.

**Responses are slow**
- Speed depends on the model, CPU/GPU, available memory and prompt length.
- Try a smaller model, check GPU use with `ollama ps`, or reduce `RAG_CHARS`.

## Security and privacy

- The server is intended for local-computer access. Do not expose it publicly without adding authentication and suitable security controls.
- Never commit or share `.env`, `credentials.json` or `token.json`.
- Gmail uses Google OAuth. Review requested permissions during sign-in.
- The app can generate Gmail drafts; review them yourself before sending.

## Project structure

```text
OLLAMA-UI/
├── IMG/                 # Screenshots and project images
├── lib/                 # Node.js helper modules
├── rust-api/            # Rust API
├── static/              # CSS and browser JavaScript
├── templates/           # Web interface
├── hulk/                # Gmail integration and CLI
├── server.js            # Local Node.js web server
├── worker.py            # Python worker
├── start.sh             # Linux launcher
├── start.bat            # Windows launcher
├── requirements.txt     # Python dependencies
├── package.json         # Node.js metadata and tests
└── .env.example         # Example configuration
```

### Native Linux desktop app

A separate native Qt desktop application is available in [`OLLAMA-Desktop/`](OLLAMA-Desktop/README.md). It is different from the browser-based web version described here.

## Tests

```bash
npm test
```
