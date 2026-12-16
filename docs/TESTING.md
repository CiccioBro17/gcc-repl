# Testing Guide

The test suite has no external test framework and runs through CTest. Python
PTY tests use only the standard library.

## Running

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

With sanitizers:

```sh
cmake -S . -B build-san -G Ninja -DCMAKE_BUILD_TYPE=Debug -DGCC_REPL_SANITIZE=ON
cmake --build build-san
ASAN_OPTIONS=detect_leaks=1 ctest --test-dir build-san --output-on-failure
```

## Test inventory

### `unit` — `tests/unit_tests.cpp`

Framework-free executable linking `gcc_repl_core`. Covers pure logic and
resource behavior:

- command parser (`parse_command`, help text);
- multiline continuation heuristic (`needs_continuation`);
- `Session` program generation, checkpoint/restore, reset;
- language catalog and executable detection;
- `TempDir` creation, move semantics, cleanup;
- `run_process` behavior (exit status, stderr capture, timeout, argument
  vector, missing executable);
- `compile_source` and `run_binary` for C and C++;
- `terminal::clear_screen` ANSI emission on a test stream;
- `LineBuffer` insertion, cursor movement, deletion operations, UTF-8
  movement/deletion.

### `integration` — `tests/integration.sh`

Drives the actual `gcc-repl` binary through stdin with `TMPDIR` pointed at a
private sandbox, and asserts stdout/stderr and exit codes. Covers:

- startup banner, help, `:quit`/`:exit`, EOF, unknown commands;
- language catalog, switching, session preservation;
- missing-compiler behavior with empty `PATH`;
- C compile/run, accumulated state, multiline loop, top-level function;
- compile failure diagnostics, `<repl>` paths, rollback, status counts;
- runtime stderr, non-zero exit status;
- `:compile` versus `:run` execution counts, `:reset`;
- `:clear` preserving state and not writing escape codes to pipes;
- no temporary files left behind.

Tests requiring `gcc`/`g++` are guarded by availability checks.

### `clear_pty` — `tests/clear_pty.py`

Requires Python 3. Opens a pseudo-terminal, starts the real binary, sends
`:clear`, verifies the ANSI sequence on the real terminal, and confirms session
source, language, and history survive clearing.

### `line_editing_pty` — `tests/line_editing_pty.py`

Requires Python 3. Seven PTY scenarios:

1. history navigation, boundaries, empty/duplicate handling;
2. unfinished draft restoration;
3. mid-line insertion and cursor boundaries;
4. Backspace, Delete, Home/End variants;
5. Ctrl+A/E/U/K/W/L;
6. Ctrl+C cancellation without history leak; Ctrl+D forward-delete and EOF;
7. multiline submission recall and indented `:history` formatting.

If Python 3 is unavailable the PTY tests are not registered; the rest of the
suite still runs.

## When adding tests

- Add pure logic tests to `unit_tests.cpp`.
- Add pipe-drivable behavior to `integration.sh`, guarding compiler-dependent
  tests when the compiler may be absent.
- Add terminal behavior to a PTY test script using the existing `Terminal`
  helper pattern; ensure processes and temp directories are always cleaned up.
- Run the normal and sanitizer suites before opening a PR, and report actual
  results.
