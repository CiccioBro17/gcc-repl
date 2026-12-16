# GCC-REPL

A small interactive multi-language REPL driven by the GNU Compiler Collection,
inspired by LLVM's Clang-REPL. It invokes the real `gcc`/`g++` (and, in the
future, other GCC frontends) as subprocesses — no GCC libraries are linked and
no shell is involved.

```
$ ./build/gcc-repl
gcc-repl 0.1.0 - type :help for commands, :quit to exit
gcc-repl[c]> #include <stdio.h>
gcc-repl[c]> printf("Hello from C!\n");
Hello from C!
gcc-repl[c]> :lang cpp
Language set to C++ (g++).
gcc-repl[cpp]> #include <iostream>
gcc-repl[cpp]> std::cout << "Hello from C++!" << std::endl;
Hello from C++!
gcc-repl[cpp]> :lang
cpp
```

## Build and run

Requirements: a C++20 compiler, CMake ≥ 3.16, and at least one of `gcc`/`g++`
on `PATH`.

```sh
cmake -S . -B build
cmake --build build
./build/gcc-repl
```

Other configurations:

```sh
# Debug
cmake -S . -B build-debug -DCMAKE_BUILD_TYPE=Debug
# AddressSanitizer + UndefinedBehaviorSanitizer
cmake -S . -B build-san -DGCC_REPL_SANITIZE=ON
# Tests
ctest --test-dir build --output-on-failure
```

## Commands

| Command | Effect |
| --- | --- |
| `:help` | Show the command list. |
| `:quit`, `:exit` | Leave the REPL. |
| `:languages` | List known frontends, whether the compiler is installed, and whether the backend is implemented. |
| `:lang <id>` | Switch to a language. Each language keeps its own session. |
| `:lang` | Show the current language. |
| `:run` | Compile and execute the current session again. |
| `:compile` | Compile the current session without executing it. |
| `:reset` | Discard the current session's source. |
| `:clear` | Clear the terminal screen. |
| `:status` | Show language, compiler path and session statistics. |
| `:history` | Show input history. |

Anything else is source code for the current language. Multi-line input is
detected automatically (continuation prompt `... `); a blank line forces
submission. A submission that fails to compile is rolled back.

## Line editing

On an interactive terminal the prompt is editable: Up/Down browse history
(including whole multiline submissions), Left/Right and Home/End move the
cursor, Backspace/Delete remove characters, Ctrl+A/E jump to the start/end,
Ctrl+U/K/W delete text, Ctrl+L clears the screen, Ctrl+C cancels the current
input and Ctrl+D ends the session. History skips empty inputs and consecutive
duplicates. When input is piped the REPL falls back to plain line input, so
scripts keep working. No external line-editing library is required.

On the same interactive terminal, C and C++ input is syntax-highlighted while
typing: keywords, builtin types, strings/chars, comments, preprocessor lines,
numbers, and operators. Highlighting is a line-local lexer, never changes the
submitted text, and is disabled for non-terminals, `TERM=dumb`, or when
`NO_COLOR` is set.

## Supported languages

| Language | Compiler | Status |
| --- | --- | --- |
| C | `gcc` | Supported |
| C++ | `g++` | Supported |
| Objective-C, Objective-C++ | `gcc`, `g++` | Detected only, not implemented |
| Fortran, Ada, Go, D, Modula-2, Rust, COBOL, ALGOL 68 | `gfortran`, `gnatmake`, `gccgo`, `gdc`, `gm2`, `gccrs`, `gcobol`, `ga68` | Detected only, not implemented |

Unimplemented or uninstalled frontends are never reported as usable: `:lang`
explains why it cannot switch to them.

## How it works

Every language session accumulates source. Directives and top-level function
definitions go into a prologue, statements go into a generated `main()`. Each
submission compiles the complete program in a private temporary directory with
an argument vector (`fork`/`execvp`, no shell), runs it with a 5-second
timeout, prints its output, and deletes the directory. See
[`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) and
[`docs/EXECUTION-MODEL.md`](docs/EXECUTION-MODEL.md) for details and known
limitations.

## Documentation

- [`ROADMAP.md`](ROADMAP.md) — development roadmap, feature IDs, statuses, and
  next priorities.
- [`CHANGELOG.md`](CHANGELOG.md) — chronological change history.
- [`CONTRIBUTING.md`](CONTRIBUTING.md) — workflow and contribution rules.
- [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) — source layout and design.
- [`docs/EXECUTION-MODEL.md`](docs/EXECUTION-MODEL.md) — compile/run semantics
  and alternatives.
- [`docs/TERMINAL.md`](docs/TERMINAL.md) — line editing, history, rendering.
- [`docs/LANGUAGES.md`](docs/LANGUAGES.md) — language support matrix.
- [`docs/TESTING.md`](docs/TESTING.md) and
  [`docs/DEVELOPMENT.md`](docs/DEVELOPMENT.md) — tests and development setup.
- [`docs/SECURITY.md`](docs/SECURITY.md) — explicit threat model (no sandbox).
- [`docs/decisions/`](docs/decisions/) — architecture decision records.

## Project status

The foundation, command system, C and C++ backends, per-language sessions,
multiline input, error handling, `:clear`, interactive line editing, and tests
are merged into `main`. Syntax highlighting is implemented on PR #4 and
awaiting merge; planned next work includes persistent history,
display-width-aware terminal rendering, interactive program stdin, and
additional language backends. See [`ROADMAP.md`](ROADMAP.md) for the full,
continuously updated plan.
