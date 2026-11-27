# Markleaf

A native C++20 desktop code and Markdown editor for Garuda Linux / KDE, built
with Qt 6 Widgets, KDE Syntax Highlighting, and QTermWidget. Launch **Markleaf**
from the application menu or its desktop shortcut.

## Features

- Tabbed editing with line numbers, undo/redo, automatic indentation, and word wrap.
- Language detection and syntax highlighting from KDE's installed definitions.
- Local autocomplete for language keywords and words in the current document.
  React, Vue, Angular, Qt, Micronaut, and Rust library keywords supplement it.
  Press Ctrl+Space or type two characters in a code file. These are lexical
  suggestions and snippets, not a semantic IntelliSense or language-server implementation.
- Lazy project explorer, new-file creation, generated-folder visibility toggle,
  and a text-based symbol outline. Double-click files to open them.
- Embedded interactive terminal, started only when requested; 1,000-line history.
  Hiding it preserves running jobs. Tools → End terminal session releases it.
- Markdown live preview, read-only viewing, headings, tables, task lists, local
  images, relative file links, HTML export, and print/PDF through the print dialog.
- Find/replace, case matching, search wrapping, go-to-line, and Markdown formatting.
- Solarized Dark (default), Dark, Light, and Follow system appearances.
- Optional local AI using Ollama or a llama.cpp-compatible chat server.

## Resource use

The editor uses raster Qt widgets and no browser runtime, background language
servers, whole-project indexer, or automatic AI process. The project filesystem
model is created only after opening a folder. Completion samples at most 128 Ki
characters and keeps at most 7,000 words. Preview refreshes after a 220 ms typing
pause, only in the active Markdown tab. Preview and outline pause above 512 KiB;
UTF-8 files up to 24 MiB can still be edited. Actual memory depends on open files,
desktop plugins, undo history, and terminal jobs.

AI model RAM/VRAM is additional to editor memory. Markleaf does not download or
start a model. Ollama requests default to two CPU threads, zero GPU layers,
2,048 context tokens, 512 output tokens, and `keep_alive: 0` to request unloading
after the response. GPU offload can be selected explicitly. llama.cpp compute
and model lifetime are configured by its server. No fixed CPU, GPU, or RAM ceiling
is promised for external servers or commands run in the terminal.

## Local AI

1. Open Tools → Local AI assistant.
2. Select Ollama, with `http://127.0.0.1:11434`, or llama.cpp / compatible, with
   `http://127.0.0.1:8080/v1`. The server must already be running.
3. Click List installed models, select one, enter a question, and press Ask.
4. Attaching code is optional and off by default. At most 8,000 characters of
   the selection/current file and 4,000 characters of the question are sent.

Only loopback endpoints are accepted. Responses stream into the panel, can be
stopped and copied, and are never automatically executed or applied. Model
installation is managed separately. One small option is
[Qwen2.5-Coder 0.5B](https://ollama.com/library/qwen2.5-coder:0.5b), listed at
about 398 MB for its quantized download; runtime memory is higher and quality
is limited compared with larger models.

## Shortcuts

| Shortcut | Action |
| --- | --- |
| Ctrl+N | New Markdown document |
| Ctrl+Shift+N | New code file (choose its extension) |
| Ctrl+O | Open files |
| Ctrl+Shift+O | Open project folder |
| Ctrl+S / Ctrl+Shift+S | Save / Save as |
| Ctrl+F | Find and replace |
| Ctrl+L | Go to line |
| Ctrl+Space | Autocomplete |
| Ctrl+` | Toggle terminal |
| Ctrl+Shift+A | Local AI panel |
| Ctrl+P | Print / PDF |
| Ctrl+Shift+E | Export Markdown to HTML |
| Ctrl+W | Close tab |

## Save behaviour

Files are saved atomically with QSaveFile, preserving UTF-8 BOM and CRLF when
present. Changes from another program produce a conflict prompt before an
overwrite. Unsaved edits require a save/discard choice before closing. Binary,
UTF-16, invalid UTF-8, and oversized files are rejected. No automatic autosave
or crash recovery is implemented; save important work regularly.

## Build and install

Dependencies on Garuda/Arch: a C++ compiler, CMake, Ninja, qt6-base,
syntax-highlighting, and qtermwidget. All were present on the target system.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$HOME/.local"
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
bash tools/install.sh
```

The development review in `review/build-review.log` is append-only and records
source/configuration files, incremental diffs, build/test output, and release
artifact sizes and checksums. No secret values belong in this log.
