# Execution Model

This document explains how GCC-REPL compiles and runs user input today, why the
model was chosen, and which alternatives are worth investigating.

## Current model: accumulated source with generated `main`

Each language owns an independent `Session` containing:

- **prologue**: preprocessor lines (`#...`) and top-level definitions;
- **body**: statements inserted inside a generated `main`;
- **submission count** and checkpoint data for rollback.

### Classification heuristic

A submission is placed in the prologue when:

- it ends (after trimming) with `}`;
- its first `{` at parenthesis depth zero is preceded by a header ending in
  `)` or beginning with `namespace `;
- the header has no top-level `;` or `=` (excluding prototypes and lambdas
  assigned to variables);
- the header does not start with `if`, `for`, `while`, `switch`, `else`, `do`,
  `try`, `catch`, or `return`.

Otherwise each non-empty line is placed in the prologue if it starts with `#`
and in the body otherwise.

### Submission flow

1. Take a checkpoint of the session buffers and submission count.
2. Append the submission (classified as above).
3. Build the complete translation unit:
   prologue + `int main(...) {` + body + `return 0;` + `}`.
4. Write it to a fresh temporary directory and invoke the real compiler with an
   argument vector (`gcc -std=c11 -O0 ...` or `g++ -std=c++20 -O0 ...`).
5. Compile timeout is 60 seconds; diagnostics have the temp path replaced with
   `<repl>`.
6. On compile failure, restore the checkpoint and report the diagnostics.
7. On success, execute the produced binary from the temp directory with a
   5-second timeout, capturing stdout and stderr separately.
8. Destroy the temporary directory (RAII) before the next prompt.

Every accepted source submission is automatically compiled and executed.
`:compile` rebuilds the current session without executing; `:run` rebuilds and
executes it again.

### Consequences

- Earlier variables and functions remain visible because every submission
  regenerates and compiles the whole program.
- Earlier statements execute again on every new submission, so side effects
  such as `printf` repeat. This is an accumulated-source wrapper, not a live
  incremental interpreter.
- State is not preserved in memory; it is reconstructed by recompiling.
- Compiled programs receive `/dev/null` as stdin, so `scanf`/`std::cin` see
  EOF. Interactive child input requires a separate explicit mode.
- Compile failure rolls back; runtime failure keeps the source because it did
  compile and run.
- Compilation time grows with accumulated source size.

## Alternatives considered

### Separate compilation units

Keep each submission as its own translation unit plus declarations header.
This can reduce recompilation and isolate code, but statements still need a
driver program; cross-submission ordering, static initializers, templates, and
symbol collisions become complicated. It does not by itself preserve live
state or avoid rerunning prior side effects unless combined with a persistent
driver.

### Persistent child process / command server

Compile new submissions as shared objects or incremental patches and load them
into a long-lived host process. This could preserve state and avoid rerunning
old statements, but requires dynamic loading, ABI management, symbol
visibility rules, and careful teardown. C++ name mangling and types crossing
submission boundaries make this a substantial project.

### Shared libraries (`dlopen`/`LoadLibrary`)

A stepping stone toward persistent execution: compile each submission into a
shared library loaded by a host. Still needs a stable C ABI bridge or runtime
symbol resolution; exposes process memory to user code without isolation.

### Incremental compilation

GCC's driver does not offer a stable, documented incremental C++ compilation
interface. Reusing precompiled headers or object files could speed rebuilding
but does not change the run-whole-program semantics.

### libgccjit

libgccjit can build C-like code in memory, but it is not a C++ frontend, needs
GCC development libraries, and duplicates the compiler-driver model. It was
rejected as a dependency; at most it could be an optional C-only accelerator.

### Embedded interpreters/cling

Clang-REPL/cling provide genuine incremental JIT semantics, but would replace
the GCC-driven architecture and add a large dependency, contrary to the
project's mission.

## Design direction

Before implementing any change to execution semantics:

1. Write a design proposal and record the decision as an ADR.
2. Keep the accumulated-source backend as the default until an alternative is
   proven reliable and testable.
3. Never claim full C++ interpreter semantics unless the underlying mechanism
   truly provides them.

The practical near-term improvements are interactive stdin as an explicit mode
and honest documentation of repeated side effects; larger persistent-execution
work remains research (`EXEC-003`).
