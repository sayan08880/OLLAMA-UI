# OLLAMA WEB UI

Local AI chat with Ollama: streaming replies, document analysis (RAG), Tavily web search and Gmail tools.

![Main interface](IMG/V2.png)

## Run

Needs: Ollama, Node.js 20+, Rust, Python 3.10+.

```bash
# Arch Linux (other distributions: use your package manager)
sudo pacman -S --needed nodejs rust python ollama
sudo systemctl enable --now ollama

ollama pull qwen2.5:1.5b        # chat model
ollama pull nomic-embed-text    # only if you set SEMANTIC_SEARCH=1

unzip OLLAMA-UI-V5.zip
cd OLLAMA-UI
chmod +x start.sh
./start.sh
```

The app opens at <http://127.0.0.1:5000>. The first run builds the Rust API (a few minutes, needs internet) and installs the Python packages.
Stop it with `CTRL + C`.

Windows (manual): `python -m venv .venv`, `.venv\Scripts\pip install -r requirements.txt`,
`cargo build --release --manifest-path rust-api/Cargo.toml`, then `node server.js`.

## Status panel

The processor icon (top right) shows service health, response times, loaded models, memory and every API.
New chat is `CTRL + SHIFT + N` and clear chat is `CTRL + L`.

## Chat commands

| Command | What it does |
|---|---|
| `/help` | list commands |
| `/webhelp` | how to get a free Tavily key |
| `/webconnect` | paste the key in the chat window (saved to `.env`) |
| `/gmailhelp` | how to create Google OAuth credentials |
| `/gmailconnect` | choose `credentials.json` and sign in |

## Document analysis (RAG)

Attach a PDF, DOCX, text or code file (up to 16 MB), then ask questions.

- The file is split into sections of about 1000 characters. Only the most relevant ones go to the model.
- Keyword search is the default. Set `SEMANTIC_SEARCH=1` to add meaning-based search with `nomic-embed-text`.
- "Summarize" style questions use sections sampled across the file, so a long document's summary is not exhaustive.
- Scanned (image-only) PDFs are not supported (no OCR).
- Documents are kept in memory. Upload again after restarting.

## Layout

| Part | Job |
|---|---|
| `server.js` | Node front server: pages, security, uploads |
| `rust-api/` | Rust API: chat streaming, document search, web search |
| `worker.py` | Python, started only when needed: PDF/DOCX text and Gmail |
| `hulk/` | Gmail code and terminal interface (`.venv/bin/python -m hulk.cli`) |

## Speed

Most of the wait is the model. After each reply the terminal shows where the time went:

```text
[time] model: first word 0.0s | model load 0.0s | reading prompt 0.0s (0 tokens) | writing 0 tokens at 0.0/s
```

| Slow part | What to try |
|---|---|
| model load | raise `OLLAMA_KEEP_ALIVE`; check free RAM |
| reading prompt | lower `RAG_CHARS`; turn web search off when not needed |
| writing | smaller model (`ollama pull qwen2.5:0.5b`, weaker answers), or a GPU (`ollama ps`) |

## Security

The server accepts connections from this computer only. Never commit or share `.env`, `credentials.json`
or `token.json`.

## Test

```bash
npm test
```
