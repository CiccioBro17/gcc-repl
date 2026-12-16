# ADR 0003 — Per-Language Accumulated-Source Sessions

## Status

Accepted. Implemented in `src/session/session.cpp` and `src/repl/repl.cpp`
(`07bf002`).

## Context

Without a GCC C++ JIT or incremental compiler API, the REPL still needs state to
persist across submissions (variables, headers, functions) and needs failed
submissions to leave the session intact. Multiple languages must not interfere
with each other.

## Decision

- Keep one `Session` per language ID in `Repl::sessions_`.
- Each session stores a **prologue** (preprocessor lines and top-level
  definitions) and a **body** (statements), plus a submission count.
- Generate a complete translation unit per run: prologue + language-specific
  `main` declaration + body + `return 0;` + `}`.
- Classify submissions into prologue/body with a documented heuristic
  (`looks_like_definition`), not a full parser.
- Take a checkpoint before appending a submission; on compilation failure
  restore the buffers and count so the rejected submission is discarded.
- Every accepted submission compiles and runs the entire generated program;
  `:compile` compiles without running; `:run` recompiles and runs; `:reset`
  clears the session.
- History (logical submissions) is owned by `Repl` and is separate from
  sessions.

## Consequences

- Earlier state is visible to later submissions because the whole program is
  rebuilt each time.
- Earlier side effects repeat on every run; this is accepted and documented.
- Compile time grows with session size.
- The heuristic can misplace classes with methods or templates spanning
  submissions; users can submit those as one balanced block.
- Rollback is simple and reliable for compile failures; runtime failures keep
  the source.

## Alternatives considered

- Incremental interpreter/JIT: not available through GCC's stable public
  interface; Clang-REPL would replace the project's core model. See
  `docs/EXECUTION-MODEL.md` for the full comparison.
- Separate compilation units/persistent child: possible future research
  (`EXEC-003`), not adopted now.
