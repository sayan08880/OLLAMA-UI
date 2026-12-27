# OLLAMA UI Project Report

**Repository:** `sayan08880/OLLAMA-UI`  
**Application version:** 5.1.0  
**Report scope:** source tree, runtime architecture, setup flow, features, security, testing, and recommendations

## 1. Executive summary

OLLAMA UI is a local-first chat application that provides a browser interface for Ollama models. It combines a Node.js front server, a Rust API service, and a Python worker into one application started with `./start.sh`.

The main user experience is a streaming chat UI. Optional capabilities extend the chat with:

- document question answering using retrieval-augmented generation (RAG);
- keyword-based document retrieval, with optional embedding-based semantic retrieval;
- Tavily web search;
- Gmail OAuth integration for reading, analyzing, and drafting email;
- a live status panel for service health, model state, memory, API timings, and recent responses;
- a terminal-oriented `hulk` package that exposes related Ollama, web-search, and Gmail workflows.

The design keeps the application bound to `127.0.0.1` and avoids a Node package dependency at runtime. The first launch builds the Rust service and creates a Python virtual environment. Documents are held in memory and are intentionally not persisted across restarts.

## 2. Technology stack

| Layer | Technology | Role |
|---|---|---|
| Browser UI | HTML, CSS, vanilla JavaScript | Chat, uploads, web/Gmail controls, status panel, response rendering |
| Front server | Node.js 20+ built-ins | Static files, request validation, uploads, service lifecycle, proxying |
| API service | Rust, Axum, Tokio, Reqwest | Streaming chat, RAG indexing/retrieval, Ollama calls, Tavily calls, health/status |
| Helper service | Python 3.10+, Flask | PDF/DOCX extraction and Gmail operations |
| Local model runtime | Ollama | Chat and optional embedding models |
| Web search | Tavily API | Optional external search context |
| Mail provider | Gmail API + Google OAuth | Optional mail read, analysis, and draft creation |
| Test runner | Cargo release tests | Rust test suite invoked by `npm test` |

The Node front server uses only built-in modules. Python dependencies are pinned in `requirements.txt`; Rust dependencies are locked in `rust-api/Cargo.lock`.

## 3. Repository structure

```text
OLLAMA-UI/
├── server.js              Node front server and service supervisor
├── worker.py              Flask worker for documents and Gmail
├── start.sh               Build, environment, dependency, and launch script
├── package.json           Node metadata and test/start scripts
├── requirements.txt       Python dependency pins
├── .env.example           Runtime configuration template
├── lib/env.js             Small .env loader/writer
├── templates/index.html   Main browser page
├── templates/logo.png     UI logo
├── static/script.js       Main browser interaction logic
├── static/status.js       Status modal and polling logic
├── static/commands.js     Chat command help and setup flows
├── static/style.css       Complete visual styling
├── rust-api/
│   ├── Cargo.toml         Rust package and dependency manifest
│   └── src/
│       ├── main.rs        API routes, Ollama/Tavily integration, state
│       └── rag.rs         Chunking, BM25 retrieval, embeddings, prompts
├── hulk/                  Terminal-oriented Python workflows
│   ├── cli.py
│   ├── config.py
│   ├── ollama_client.py
│   ├── web_search.py
│   ├── gmail_service.py
│   └── gmail_ai.py
├── IMG/                   Screenshots and UI assets
└── README.md              User setup and feature guide
```

Ignored runtime material includes `.env`, Gmail credentials and tokens, Python virtual environments, Python caches, Node modules, and Rust build output.

## 4. Runtime architecture

### 4.1 Process topology

```text
Browser
   │  http://127.0.0.1:5000
   ▼
Node.js front server (server.js)
   ├── serves HTML/CSS/JavaScript/images
   ├── validates local host and browser POST marker
   ├── accepts uploads and forwards extracted text
   ├── starts and monitors Rust API on an ephemeral loopback port
   └── starts Python worker only when a worker operation is requested

Rust API (loopback only)
   ├── streams chat responses from Ollama
   ├── indexes and retrieves uploaded documents
   ├── optionally calls the embedding model
   ├── optionally calls Tavily
   └── reports health and timing information

Python worker (loopback only, on demand)
   ├── extracts PDF and DOCX text
   └── performs Gmail OAuth/API operations

Ollama (normally localhost:11434)
   └── chat and embedding model inference
```

The Node service generates a random worker token at startup. It passes that token to both child services, and both child services reject requests without the matching `X-Worker-Token` header. Child processes also monitor their parent so that they exit if the Node process disappears.

### 4.2 Startup sequence

`start.sh` performs the following work:

1. Resolves its own directory so it can be launched from another directory.
2. Verifies Node.js, Python 3, and Cargo are available.
3. Checks that Node.js is version 20 or newer.
4. Builds the Rust API in release mode.
5. Creates `.venv` if it does not exist.
6. Installs Python requirements when the requirements file differs from the last installed copy.
7. Creates a private `.env` from `.env.example` if needed.
8. Waits for the browser endpoint and opens it with `xdg-open`.
9. Replaces the shell process with `node server.js`.

The Rust API is started by Node at an available loopback port. The Python worker is started lazily when PDF/DOCX extraction or Gmail work is needed.

## 5. Web application features

### 5.1 Streaming local chat

The browser sends a chat request to the Node server, which proxies it to Rust. Rust calls Ollama's chat endpoint with streaming enabled and sends text chunks directly back to the browser. Closing the browser response triggers an abort path, allowing the active Ollama request to be cancelled when the user presses Stop or leaves the page.

The selected model can come from the models returned by Ollama. The configured default model is `qwen2.5:1.5b`, but this can be changed through `.env`.

### 5.2 Document analysis / RAG

The upload path supports PDF, DOCX, and a broad set of text and source-code extensions. The Node server:

- strips directory information from the supplied filename;
- rejects unknown extensions;
- limits uploads to 16 MiB;
- rejects NUL-containing text uploads;
- uses Python for PDF/DOCX extraction;
- sends extracted pages to the Rust indexer.

Rust limits the in-memory document corpus to 10 documents and 2,000,000 characters per indexed document. Text is split into roughly 1,000-character chunks with 150-character overlap, with a preference for paragraph, line, sentence, and word boundaries.

Retrieval behavior:

- BM25-style keyword retrieval is always available.
- Broad summary questions sample evenly through the document.
- `SEMANTIC_SEARCH=1` starts background embedding generation using `EMBED_MODEL`.
- Semantic retrieval is used when the embedding index is ready; keyword retrieval remains the fallback.
- The selected chunks are placed into a system prompt before the user's question is sent to Ollama.

Documents are stored in process memory. A server restart removes the index and the user must upload the file again. Image-only scanned PDFs are not OCR'd and may produce no readable text.

### 5.3 Tavily web search

The web-search button enables a chat request to call Tavily. Rust limits the query to 400 characters, requests up to three basic results, truncates each source excerpt to 700 characters, and adds a prompt telling the model to treat search results as data rather than instructions. Source titles and URLs are included in the generated context.

The `/webconnect` command validates the expected `tvly-` key format, attempts to verify it through Tavily, and writes the key into the local `.env` file with owner-only permissions. If verification cannot be completed, the key is still saved with a clear status message.

### 5.4 Gmail integration

Gmail is optional and uses a desktop OAuth client. The web UI supports:

- uploading and validating a Google Desktop Application credentials JSON file;
- OAuth sign-in in a local browser flow;
- checking connection status;
- reading up to five recent, non-trash messages;
- converting HTML message content to text;
- AI analysis with summary, category, important points, action required, and suggested reply sections;
- generating a draft;
- optionally saving the draft to Gmail.

The application does not send email through the draft action. Gmail access uses `gmail.readonly` and `gmail.compose` scopes. The OAuth token is written with mode `0600` on Unix-like systems.

The Python worker streams one JSON line per analyzed email, so the browser can show results progressively instead of waiting for every email to finish.

### 5.5 Status panel

The processor/status control polls `/api/status` every three seconds while open. It exposes three views:

- **Health:** Node uptime, Rust response, Ollama status, Python worker state, web search, Gmail, last error, last response, and memory.
- **Model:** loaded Ollama models, response timing history, token counts, and tokens per second.
- **API:** request counts, errors, last status, last latency, and active configuration.

Rust keeps the newest 10 response timing records in memory. Node tracks calls and errors for the browser-facing API endpoints for the lifetime of the process.

## 6. API surface

### Browser-facing Node routes

| Method | Path | Purpose |
|---|---|---|
| `GET` | `/` | Main UI |
| `GET` | `/api/status` | Combined Node/Rust/Ollama/service status |
| `GET` | `/api/models` | Ollama model list and default model |
| `GET` | `/api/settings` | Current optional-feature state |
| `GET` | `/api/gmail/status` | Gmail connection state |
| `POST` | `/api/chat` | Streaming chat proxy |
| `POST` | `/api/upload` | File upload, extraction, and indexing |
| `POST` | `/api/warm` | Preload a model in Ollama |
| `POST` | `/api/settings/web-key` | Validate/save Tavily key |
| `POST` | `/api/settings/gmail-credentials` | Validate/save Gmail credentials |
| `POST` | `/api/gmail/connect` | Start or refresh Gmail OAuth |
| `POST` | `/api/gmail/read` | Read recent Gmail messages |
| `POST` | `/api/gmail/analyze` | Stream AI analysis of recent messages |
| `POST` | `/api/gmail/draft` | Generate and optionally save a Gmail draft |

### Internal Rust routes

The Rust service exposes the corresponding internal operations (`/chat`, `/index`, `/models`, `/warm`, `/settings`, `/status`, and `/web-key`) plus `/health`. These routes bind to loopback and require the startup-generated worker token.

### Internal Python worker routes

The worker exposes `/health`, `/extract`, and the Gmail routes `/gmail/status`, `/gmail/connect`, `/gmail/read`, `/gmail/analyze`, and `/gmail/draft`. Every route is protected by the worker token.

## 7. Configuration

The primary configuration is `.env`, created from `.env.example` on first startup.

| Variable | Default | Description |
|---|---|---|
| `PORT` | `5000` | Browser-facing Node port |
| `OLLAMA_URL` | `http://localhost:11434` | Ollama server URL |
| `OLLAMA_MODEL` | `qwen2.5:1.5b` | Default chat model |
| `OLLAMA_NUM_CTX` | `4096` | Ollama context size |
| `OLLAMA_KEEP_ALIVE` | `30m` | Model retention time |
| `EMBED_MODEL` | `nomic-embed-text` | Embedding model when semantic search is enabled |
| `SEMANTIC_SEARCH` | `0` | Set to `1` to build/use semantic document retrieval |
| `RAG_CHARS` | `3000` | Approximate document context characters per question |
| `TAVILY_API_KEY` | empty | Optional Tavily key |
| `TAVILY_BASE_URL` | `https://api.tavily.com` | Tavily API base URL |
| `GMAIL_CLIENT_FILE` | `credentials.json` | Google desktop credentials path |
| `GMAIL_TOKEN_FILE` | `token.json` | OAuth token path |
| `GMAIL_MAX_READ` | `5` | Maximum Gmail messages read/analyzed |
| `PYTHON` | auto-detected | Optional Python executable override |

Relative Gmail credential/token paths are resolved from the project root by the Python configuration module. Secrets should never be committed.

## 8. Security and privacy review

### Positive controls present

- Browser server binds to `127.0.0.1` rather than all interfaces.
- The Node server rejects requests with an unexpected `Host` header.
- Browser POST routes require the `X-Ollama-UI: 1` marker.
- Internal Rust/Python services require a random per-process worker token.
- Internal services bind to loopback.
- Upload sizes are limited at both Node and Python/Rust layers.
- Uploaded filenames are reduced to their basename before use.
- Text uploads are checked for binary NUL bytes.
- Tavily and Gmail secrets are kept outside tracked source files when setup is followed correctly.
- `.env`, credentials, tokens, virtual environments, caches, and build artifacts are ignored by Git.
- `.env`, Gmail credentials, OAuth tokens, and saved Tavily keys are written with owner-only permissions on Unix-like systems.
- Prompts for web results and email content explicitly treat external content as untrusted data.
- Gmail draft functionality is intentionally separate from sending; the current flow does not send mail.

### Important limitations and risks

1. **The browser-facing `X-Ollama-UI` header is not authentication.** Any local process able to reach the port can reproduce the header. The design is appropriate for a personal local application, but it should not be exposed to a LAN or public network without real authentication and CSRF protection.
2. **The local server is trusted with plaintext prompt content.** Anyone with access to the local user account or process can inspect the running application and its files.
3. **Web and email content still enters an LLM prompt.** The prompt-injection warnings help, but they are not a complete security boundary. Users should treat generated answers, suggested replies, and web research as untrusted output.
4. **Gmail scopes are sensitive.** The compose scope permits creation of drafts. OAuth credentials and tokens must be backed up and protected carefully.
5. **No persistent document authorization exists.** Any browser using the local port can use documents already indexed in the current process because there is no user identity layer.
6. **No automated browser or integration tests are present.** The current test command covers Rust tests only.
7. **The Node server does not define an explicit maximum for all proxied request bodies beyond the relevant route handling.** The upload route has a 16 MiB cap and JSON helpers have limits; future endpoints should keep explicit limits.

## 9. Testing and verification

The repository defines:

```bash
npm test
```

This runs:

```bash
cargo test --release --manifest-path rust-api/Cargo.toml
```

The test command is focused on the Rust code. There are no dedicated JavaScript, Python, browser, API integration, or end-to-end test scripts in `package.json`.

Recommended verification layers are:

1. Run `npm test` for Rust unit tests.
2. Run `node --check server.js` and `node --check static/script.js` for JavaScript syntax validation.
3. Run Python compilation checks for `worker.py` and `hulk/*.py`.
4. Start the application with Ollama available and verify `/api/status`, chat streaming, model switching, upload/indexing, web search, and Gmail flows.
5. Verify that the application refuses direct requests to child services without the worker token.
6. Verify secret-file permissions and confirm `git status` does not show `.env`, credentials, tokens, `.venv`, or build output.

## 10. Operational requirements

For the documented Arch Linux flow, the user needs:

- Node.js 20 or newer;
- Rust/Cargo;
- Python 3.10 or newer;
- Ollama running as a service;
- a pulled chat model, normally `qwen2.5:1.5b`;
- `nomic-embed-text` only when semantic search is enabled;
- `curl` and `xdg-open` for the automatic browser-opening behavior in `start.sh`;
- internet access on first Rust build and Python dependency installation.

The application itself should be stopped with `Ctrl+C`. Child services are designed to stop when the parent Node process receives `SIGINT` or `SIGTERM`.

## 11. Strengths

- Simple local installation and one-command startup.
- Clear separation between the browser gateway and specialized backend services.
- No external Node runtime package dependency.
- Rust provides efficient streaming and retrieval logic.
- Python libraries are used where mature PDF, Google API, and OAuth support is valuable.
- Good defensive limits around uploads, in-memory documents, Gmail counts, and source excerpt sizes.
- Helpful setup commands and an operational status panel for non-expert users.
- The README clearly documents model setup, optional features, performance hints, and secret handling.
- Web and Gmail prompt construction includes explicit untrusted-content guidance.

## 12. Recommended next improvements

### High priority

1. Add automated tests for Node route validation, upload limits, worker-token enforcement, and child-process cleanup.
2. Add integration tests using a mocked Ollama/Tavily/Gmail service so core flows can run in CI without real credentials.
3. Add a real local authentication option if the server may ever bind beyond loopback.
4. Add a clear error boundary for malformed or unexpectedly shaped upstream Ollama, Tavily, and Gmail responses.
5. Add an explicit privacy notice in the UI before enabling web search or Gmail access.

### Medium priority

1. Add OCR support or a clear scanned-PDF detection message for image-only documents.
2. Make document persistence optional and encrypted if users need indexes across restarts.
3. Add configurable logging levels and structured request IDs for troubleshooting.
4. Add a health-check command that validates prerequisites before starting the browser.
5. Consolidate duplicated Ollama/web-search logic between Rust and the `hulk` Python CLI where practical.
6. Add a lock or state marker around concurrent semantic-index generation to show when an index is ready in the UI.

### Nice to have

1. Add export or copy controls for document citations and web sources.
2. Add accessibility testing for keyboard navigation, focus states, and screen-reader labels.
3. Add a Docker or systemd user-service option for repeatable deployment.
4. Add a versioned API schema or typed request/response definitions shared across frontend and backends.

## 13. Overall assessment

OLLAMA UI is a thoughtfully structured personal local AI assistant rather than a production multi-user service. Its strongest qualities are the local-first privacy posture, a practical split between Node/Rust/Python responsibilities, responsive streaming behavior, and a broad feature set built around Ollama.

It is suitable for a single trusted user on the same computer, provided secrets remain private and optional Gmail/web features are enabled deliberately. Before wider network exposure or production use, authentication, integration testing, stronger request protection, observability, and a more explicit privacy/security model should be added.

