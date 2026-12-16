# ADR 0004 — Custom Terminal Line Editor

## Status

Accepted. Implemented in `src/repl/line_buffer.*` and
`src/repl/line_editor.*` (PR #2, merged `22ed0a9`); screen clearing extracted
to `src/util/terminal.*` (PR #1, merged `0ed84ea`).

## Context

Piped input needs plain line reading, but interactive users expect editable
prompts, history navigation, and control keys. Adding readline/libedit brings
an external dependency and license/portability considerations and owns history
outside the REPL's logical-submission model. The REPL also needs to preserve
existing scripted behavior and restored terminal state on every exit path.

## Decision

- Implement a small custom editor using POSIX termios and ANSI sequences.
- Separate pure editing state (`LineBuffer`) from terminal I/O and rendering
  (`LineEditor`); no terminal calls occur in `LineBuffer`.
- Activate interactive mode only when stdin/stdout are the real `std::cin` and
  `std::cout` and both are TTYs; otherwise print the prompt and use
  `std::getline`.
- Manage termios with an RAII `RawMode` guard that restores saved attributes
  on destruction/early returns.
- Decode keys in `LineEditor`: arrows, Home/End variants, Delete, Backspace,
  Ctrl+A/B/E/F/U/K/W/L/C/D, and UTF-8 lead-byte sequences.
- Keep history in `Repl`: logical submissions, empty and consecutive duplicates
  skipped, multiline entries recalled via queued continuation lines, draft
  restoration on Down.
- Ctrl+L and `:clear` both use the shared `terminal::clear_screen` utility
  with non-interactive safety.

## Consequences

- No external line-editing dependency; piped scripts remain unchanged.
- Persistent history is not yet implemented; history lives in memory.
- Rendering assumes one byte per terminal column, so wrapped lines and
  double-width characters may misplace the cursor (planned `TERM-005`–`007`).
- Windows uses the plain fallback because no raw-mode implementation exists
  yet.
- Syntax highlighting (`TERM-010`) must remain in the rendering layer and must
  not contaminate `LineBuffer`.

## Alternatives considered

- GNU readline/libedit: rejected for dependency and history-model reasons.
- Using `termios` canonical mode with no custom editor: rejected because it
  cannot provide editing/history in a controlled way.
- A pseudo-terminal-based child or full-screen TUI library: unnecessary
  complexity for a single-line editor.
