# Changelog

All notable changes to GCC-REPL are recorded here. The project follows a
simple chronological format; formal release versioning begins with the first
tagged release.

## Unreleased

### Feature branch, awaiting merge

- **Syntax highlighting (PR #4, `feature/syntax-highlighting`):** pure
  per-line C/C++ tokenizer, ANSI colored redraws in `LineEditor`, disabled for
  non-TTY/`TERM=dumb`/`NO_COLOR`, unit and `highlighting_pty` tests.

### Documentation

- Added `ROADMAP.md` with feature identifiers, statuses, dependencies, and the
  phased development plan.
- Added `CONTRIBUTING.md`, `CHANGELOG.md`, `docs/DEVELOPMENT.md`,
  `docs/TESTING.md`, `docs/LANGUAGES.md`, `docs/EXECUTION-MODEL.md`,
  `docs/TERMINAL.md`, `docs/SECURITY.md`, and ADRs `0001`–`0004`.
- Registered syntax highlighting (`TERM-010`) as the next terminal feature
  and tracked its implementation on PR #4.
- Updated README status to reflect merged line editing and point to the new
  documentation.

## 2026-12-16 — Interactive line editing and history (PR #2, `22ed0a9`)

### Added

- Custom raw-mode `LineEditor` with termios RAII restoration and plain fallback
  for non-terminals.
- `LineBuffer` editing operations with UTF-8-aware movement and deletion.
- Key bindings: arrows, Home/End, Ctrl+A/E/B/F, Backspace/Delete, Ctrl+U/K/W,
  Ctrl+L, Ctrl+C, Ctrl+D.
- Logical (possibly multiline) in-memory history, consecutive-duplicate
  filtering, draft restoration, and multiline recall at continuation prompts.
- Project-local AST-free source handling unchanged; history displayed with
  indented continuation lines.
- `tests/line_editing_pty.py` PTY test suite and `.gitignore` entry for Python
  caches.

### Changed

- Ctrl+L in the editor uses the shared `terminal::clear_screen` utility after
  rebasing onto PR #1.

## 2026-12-16 — `:clear` command (PR #1, `0ed84ea`)

### Added

- `terminal::clear_screen` utility: ANSI clear on interactive POSIX terminals,
  Windows console API path, explicit `Unsupported` result for non-interactive
  stdout.
- `:clear` REPL command that only affects the display.
- Unit, integration, and `tests/clear_pty.py` PTY tests.

## 2026-12-16 — Initial foundation (`07bf002`)

### Added

- C++20/CMake project, static core library, and `gcc-repl` executable.
- Command parser and REPL loop with `:help`, `:quit`/`:exit`, `:languages`,
  `:lang`, `:compile`, `:run`, `:status`, `:reset`, `:history`.
- Language catalog with PATH-based compiler detection; C and C++ backends.
- Accumulated-source sessions with generated `main`, rollback on compile
  failure, multiline continuation heuristic, and `<repl>` diagnostic paths.
- POSIX process runner (`fork`/`execvp`, timeouts, output capture) and RAII
  temporary directories.
- Unit tests (`tests/unit_tests.cpp`), pipe-driven integration tests
  (`tests/integration.sh`), sanitizer build option, README and architecture
  documentation.
