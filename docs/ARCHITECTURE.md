# Architecture

GCC-REPL is a small interactive shell that drives the real GCC compiler
executables. It does not link against GCC libraries and does not embed an
interpreter. This document describes the current design and its deliberate
limitations.

## Source layout

```
src/
├── main.cpp                 entry point: builds a Repl on std::cin/out/err
├── repl/
│   ├── command.{h,cpp}      ':' command parser and help text
│   ├── input.{h,cpp}        multiline continuation heuristic
│   ├── line_buffer.{h,cpp}  pure text/cursor editing state (UTF-8 aware)
│   ├── line_editor.{h,cpp}  raw-mode terminal reading and redrawing
│   └── repl.{h,cpp}         the loop, sessions, commands, compile/run wiring
├── languages/
│   └── language.{h,cpp}     language catalog and PATH-based compiler detection
├── session/
│   └── session.{h,cpp}      per-language accumulated source and program builder
├── compiler/
│   └── compiler.{h,cpp}     source file generation, compiler invocation, execution
└── util/
    ├── process.{h,cpp}      fork/execvp runner with redirects and timeout
    ├── terminal.{h,cpp}     interactive screen clearing capability
    └── temp_dir.{h,cpp}     move-only RAII temporary directory
```

Every file has one responsibility and there is no inheritance anywhere. The
executable links a static core library (`gcc_repl_core`) that the unit tests
also link.

## Languages

`language.h` defines a plain-data `LanguageSpec`: identifier, display name,
compiler executable, source extension, standard flag, extra arguments, `main`
declaration and an `implemented` flag. `language_catalog()` contains every GCC
frontend listed in the project brief, with only C and C++ marked implemented.

Availability is always detected at runtime by searching `PATH`
(`find_executable`). A language is *usable* only when it is implemented **and**
its compiler is found. `:languages` shows the difference between "not found"
and "not implemented"; `:lang` refuses both with an explicit message.

Adding a new compiler-driven backend means filling in its `LanguageSpec` and,
if its build model differs from "compile one file, run one binary" (Ada,
Fortran modules, Go packages), adding the corresponding support in the compiler
layer. The flag is only flipped after the backend is tested.

## Execution model: accumulated source, wrapped main

Each language owns a `Session` that stores source in two buffers:

* **prologue** – preprocessor directives and top-level definitions, emitted
  before `main`;
* **body** – statements, emitted inside `main`.

A submission is classified as a top-level definition when it is a balanced
block ending in `}` whose header ends with `)` (or starts with `namespace `),
has no top-level `;` or `=`, and does not begin with a control keyword such as
`if`, `for`, `while`. This is a heuristic, not a parser.

On every submission the REPL:

1. takes a checkpoint of the session,
2. appends the submission,
3. generates the complete program (`main` wrapper + prologue + body),
4. compiles it in a fresh temporary directory,
5. on success executes the binary and prints its stdout/stderr,
6. on compilation failure prints the compiler's diagnostics and restores the
   checkpoint, so a rejected submission never poisons the session.

Consequences of this model:

* State such as `int x = 5;` declared in an earlier submission is visible to
  later submissions because they are compiled into the same `main`.
* The whole program runs once per submission. Statements from earlier
  submissions execute again on every new submission. This is the honest
  behaviour of an accumulated-source REPL, not Clang-REPL's incremental
  interpreter; each submission appears exactly once in the generated program.
* A runtime failure keeps the source (the program did run) and reports the
  exit status or timeout.
* Execution is bounded to 5 seconds and stdin is connected to the null device,
  so runaway or interactive user programs cannot hang the shell.
* Compilation diagnostics are rewritten so the temporary source path appears
  as `<repl>`.

`:compile` runs steps 1–4 for the existing source without executing; `:run`
recompiles and executes the existing source; `:reset` clears the session.

## Processes and temporary files

`run_process` uses `fork` + `execvp` with an argument vector. No command
string is ever built or passed to a shell, so user source cannot become shell
syntax. The child redirects stdin/stdout/stderr to files inside the temporary
directory. The parent reads both output files, polls `waitpid(WNOHANG)` with a
deadline, and kills the child with `SIGKILL` on timeout. An `O_CLOEXEC` pipe
reports `exec` failures (for example a missing compiler) back to the parent.

`TempDir` creates a unique directory with `mkdtemp` (mode 0700) under the
system temporary directory (`TMPDIR` is honoured) and removes it recursively
on destruction. Each compilation gets its own directory, and the directory is
destroyed before the REPL prompts again, so neither binaries nor source files
outlive the operation that created them.

## Input handling

Input is complete when brackets are balanced (ignoring literals and comments),
the last line does not end with `\` or an operator, and preprocessor lines are
not continued. While input is incomplete the `... ` prompt is shown; an empty
line forces submission.

Commands are any line whose first non-space character is `:` while no input is
pending. Ordinary lines are source code.

## Screen clearing

`:clear` is display-only. `terminal::clear_screen` emits the ANSI clear
sequence (`ESC[2J` followed by `ESC[H`), or uses the Windows console API when
available, and never touches sessions, language selection, history or running
processes. When standard output is not an interactive terminal (a pipe or a
log file) the command reports that clearing is unavailable instead of writing
escape codes into the stream. Tests can pass any output stream; on POSIX only
`std::cout` is checked against `isatty`.

### Interactive line editing

`LineEditor` (`src/repl/line_editor.*`) reads one physical line at a time. When
stdin and stdout are the real `std::cin`/`std::cout` attached to a terminal it
switches the terminal to a raw-ish mode (no canonical buffering, no echo, no
signal keys), interprets key presses itself and repaints the line with ANSI
sequences. `RawMode` is a scoped RAII object, so the original termios settings
are restored on every exit path. Everywhere else — piped scripts, tests,
unsupported platforms — it falls back to printing the prompt and calling
`std::getline`, which keeps the REPL fully scriptable.

Editing rules live in `LineBuffer`, a pure, unit-tested text buffer with a
cursor: insertion at the cursor, Left/Right (UTF-8 aware), Home/End,
Backspace/Delete, Ctrl+A/E/B/F, Ctrl+U/K/W. `LineEditor` maps terminal keys to
those operations:

| Key | Action |
| --- | --- |
| Up / Ctrl+P, Down / Ctrl+N | history navigation, restoring the unfinished draft |
| Left/Right, Home/End, Ctrl+A/E/B/F | cursor movement |
| Backspace, Delete, Ctrl+U, Ctrl+K, Ctrl+W | deletion |
| Ctrl+L | clear the screen via `terminal::clear_screen` and redraw the current line |
| Ctrl+C | cancel the current input |
| Ctrl+D | delete forward, or end the session on an empty line |

History belongs to the REPL, not the editor. The REPL stores whole logical
submissions (possibly multiline), drops empty inputs and consecutive
duplicates, and passes the list to `read_line`. When a recalled entry spans
several physical lines, the editor puts its first line in the buffer and queues
the remaining ones: each following `... ` continuation prompt is prefilled
with the next physical line, so one Up press recalls the whole submission while
still allowing per-line editing. Recalling keeps the current unfinished line as
a draft until Down returns to the newest position.

Syntax highlighting (`src/repl/highlighter.*`) is a stateless per-line lexer
separate from `LineBuffer`. It emits sorted token spans for C/C++ keywords,
builtin types, strings, characters, comments, preprocessor lines, numbers, and
operators; REPL commands and unknown languages are left plain. `LineEditor`
renders the spans with ANSI SGR codes only when interactive and color is
enabled (`NO_COLOR` unset and `TERM` not `dumb`). Color sequences are emitted
around the original bytes, so the buffer and cursor arithmetic are unchanged.
Because each physical line is highlighted independently, block comments or
strings spanning lines are only styled per line.

Known limits of the custom editor: cursor arithmetic assumes every byte is one
terminal column, so editing is approximate on very long wrapped lines and with
double-width characters; history is still in-memory only; Windows uses the
plain fallback because there is no raw-mode implementation yet.

## Known limitations

* Only C and C++ have backends. Other frontends are catalogued and detected
  but refused by `:lang`.
* Class/struct definitions with methods, templates spanning several
  submissions, and other constructs whose placement the heuristic gets wrong
  may need to be submitted as a single balanced block.
* The process layer is POSIX-only (`#error` on Windows); CMake and the
  filesystem utilities are already portable.
* History lives in memory for the current process only; there is no line
  editing library (no readline dependency).
* No persistent process or incremental compilation yet. `libgccjit` was
  evaluated as a possible optional accelerator for C, but it is not a C++
  frontend, would require GCC development libraries, and would duplicate the
  compiler-driver model, so it is deliberately not a dependency.

## Testing

* Unit tests (`tests/unit_tests.cpp`, no framework) cover the parser,
  continuation heuristic, session building/rollback, catalog and detection,
  temp directory lifetime, process runner semantics, and C/C++ compilation.
* Integration tests (`tests/integration.sh`) drive the real executable through
  stdin, including a missing-compiler run with an empty `PATH` and a check that
  no temporary files remain.
* `-DGCC_REPL_SANITIZE=ON` builds the whole project with ASan and UBSan.
