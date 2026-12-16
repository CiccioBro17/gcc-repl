# Development Guide

## Requirements

- A C++20 compiler (GCC or Clang) supported by CMake ≥ 3.16.
- CMake and a build tool (Make or Ninja).
- At least one of `gcc` / `g++` on `PATH` for the C/C++ backends and most
  integration tests.
- Python 3 (standard library only) for the PTY tests. They are skipped if
  Python 3 is not found.
- Bash for `tests/integration.sh`.

## Building

```sh
cmake -S . -B build
cmake --build build
./build/gcc-repl
```

Other configurations:

```sh
# Debug build
cmake -S . -B build-debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build-debug

# AddressSanitizer + UndefinedBehaviorSanitizer
cmake -S . -B build-san -DGCC_REPL_SANITIZE=ON
cmake --build build-san
```

## Running tests

```sh
ctest --test-dir build --output-on-failure
```

See `docs/TESTING.md` for the test inventory, sanitizer runs, and PTY test
details.

## Source layout

See `docs/ARCHITECTURE.md`. In short:

- `src/repl/` — REPL loop, commands, input heuristics, line buffer/editor.
- `src/session/` — per-language source accumulation and program generation.
- `src/languages/` — language catalog and compiler discovery.
- `src/compiler/` — compile and run orchestration.
- `src/util/` — process runner, RAII temp directories, terminal utility.
- `tests/` — unit tests, integration script, Python PTY tests.
- `docs/` — architecture, testing, terminal, languages, execution model,
  security, and decision records.

## Development workflow

- Branch from `main`; never commit directly to `main`.
- Keep commits small and focused; run the test suite after each meaningful
  change.
- Update documentation alongside behavior changes, especially `ROADMAP.md` and
  relevant `docs/` files.
- Significant architectural decisions are recorded in `docs/decisions/`.
- Pull Requests are left open for review and are not merged automatically.

## Working on terminal features

`LineEditor` only activates when stdin/stdout are the real `std::cin` and
`std::cout` attached to a TTY. Use the PTY test harness pattern in
`tests/line_editing_pty.py` (stdlib `pty`/`select`) to test interactive
behavior. Keep pure editing state in `LineBuffer` and rendering/IO in the
editor or terminal helper so unit tests remain deterministic.

## Manual smoke test

```sh
./build/gcc-repl
# Try:
:help
#include <stdio.h>
int x = 41;
printf("x=%d\n", x);
:compile
:run
:history
:status
:clear
:quit
```

Use a real terminal to exercise line editing (arrows, Home/End, Ctrl keys);
piped input uses the plain fallback.
