# OLLAMA DESKTOP

NATIVE **KDE / QT 6** DESKTOP CHAT CLIENT FOR LOCAL [OLLAMA](https://ollama.com) MODELS.

---

## FEATURES

- STREAMING CHAT WITH ANY INSTALLED OLLAMA MODEL
- MODEL DROPDOWN (AUTO-REFRESH FROM LOCAL API)
- ONLINE / OFFLINE STATUS INDICATOR
- **FILE ATTACH** (TOP-BAR 📎) FOR DOCUMENTS AND SOURCE CODE
- CLEAR / NEW CHAT
- STOP GENERATION (ESC OR STOP BUTTON)
- ASSISTANT REPLIES RENDER **BOLD**, *ITALIC*, ~~UNDERLINE~~, AND `CODE` (NOT RAW ASTERISKS)
- KEYBOARD SHORTCUTS:
  - **ENTER** — SEND
  - **SHIFT+ENTER** — NEW LINE
  - **CTRL+SHIFT+A** — ATTACH FILE
  - **CTRL+SHIFT+N** — NEW CHAT
  - **CTRL+L** — CLEAR CHAT
  - **ESC** — STOP GENERATING
- PURE C++17 + QT 6 WIDGETS

### SUPPORTED ATTACHMENTS

ONLY **TEXT** AND **PROGRAMMING SOURCE** FILES.

| CATEGORY | EXAMPLES |
|----------|----------|
| TEXT / DATA | `.TXT` `.MD` `.CSV` `.TSV` `.JSON` `.XML` `.YAML` `.LOG` `.INI` `.TOML` |
| PROGRAMMING | `.C` `.CPP` `.H` `.HPP` `.PY` `.JS` `.TS` `.JAVA` `.GO` `.RS` `.RB` `.CS` `.PHP` `.HTML` `.CSS` `.SQL` `.SH` `.CMAKE` `.QML` `.LUA` `.R` `.DART` … |

**PDF, DOC, DOCX, XLS, XLSX AND OTHER BINARY OFFICE FILES ARE NOT SUPPORTED.**

----------|------------|
| DOCUMENTS | `.PDF` `.DOC` `.DOCX` `.ODT` `.RTF` `.TXT` `.MD` |
| SPREADSHEETS | `.XLS` `.XLSX` `.XLSM` `.ODS` `.CSV` `.TSV` |
| PRESENTATIONS | `.PPT` `.PPTX` `.ODP` |
| PROGRAMMING | `.C` `.CPP` `.H` `.HPP` `.CS` `.JAVA` `.KT` `.PY` `.RB` `.GO` `.RS` `.SWIFT` `.JS` `.TS` `.VUE` `.PHP` `.HTML` `.CSS` `.JSON` `.XML` `.YAML` `.SQL` `.SH` `.CMAKE` `.QML` `.LUA` `.R` `.DART` … |

TEXT AND SOURCE FILES: UP TO 512 KB. OFFICE/PDF: BEST-EFFORT TEXT EXTRACT.

---

## HOW TO BUILD AND RUN (IMPORTANT)

IF YOU SEE A CMAKE ERROR ABOUT **CMakeCache.txt** OR A PATH UNDER `Downloads/Browser`, THE OLD `BUILD` FOLDER IS STALE. DELETE IT AND RECONFIGURE:

```bash
cd /home/sayan/.AI/OLLAMA-DESKTOP

# 1. REMOVE STALE BUILD CACHE (REQUIRED AFTER MOVING THE PROJECT)
rm -rf build

# 2. CONFIGURE
cmake -S . -B build

# 3. COMPILE
cmake --build build -j"$(nproc)"

# 4. START OLLAMA (OTHER TERMINAL IF NEEDED)
ollama serve

# 5. RUN THE APP
./build/OLLAMA-DESKTOP
```

### REQUIREMENTS

FEDORA / SIMILAR:

```bash
sudo dnf install gcc-c++ cmake make qt6-qtbase-devel
```

UBUNTU / DEBIAN:

```bash
sudo apt install build-essential cmake qt6-base-dev
```

OLLAMA MUST BE INSTALLED AND RUNNING, WITH AT LEAST ONE MODEL PULLED (`ollama pull llama3.2`).

---

## API

| ENDPOINT | PURPOSE |
|----------|---------|
| `GET /api/tags` | LIST MODELS |
| `POST /api/chat` | STREAMING CHAT |

BASE URL: `http://127.0.0.1:11434`

---

## PROJECT LAYOUT

```text
OLLAMA-DESKTOP/
├── CMakeLists.txt
├── README.md
├── src/
│   ├── main.cpp
│   ├── mainwindow.h / mainwindow.cpp
│   ├── ollamaclient.h / ollamaclient.cpp
│   └── chatmessage.h / chatmessage.cpp
└── resources/
    └── resources.qrc
```

---

## LICENSE

USE FREELY FOR PERSONAL AND LOCAL PROJECTS.
