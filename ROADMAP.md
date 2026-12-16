# GCC-REPL Development Roadmap

This is the living engineering roadmap for GCC-REPL. It describes the actual
state of the repository, the architecture that exists today, the work that
remains, and the order in which that work should be approached.

It is updated whenever a feature is implemented, a design decision changes, a
limitation is discovered, or priorities move. A feature is only marked
**Completed and verified** when its implementation is merged into `main`, its
tests exist and pass, and its documentation is updated. Implementation on an
unmerged branch is explicitly labelled as awaiting merge.

- Repository: <https://github.com/CiccioBro17/gcc-repl>
- Audited baseline: `main` at `22ed0a9` (PR #1 `:clear` and PR #2 line
  editing merged)
- Status values: `Not started`, `[~] In progress`, `Completed and verified`,
  `[!] Blocked`, `[?] Under investigation`, `[-] Deferred`
- Priorities: `P0` critical, `P1` high, `P2` normal, `P3` low, `P4` research

---

## Current state summary

### What works today

- C++20 code base, CMake build, optional ASan/UBSan build.
- Interactive REPL loop with `:help`, `:quit`/`:exit`, `:languages`, `:lang`,
  `:compile`, `:run`, `:reset`, `:status`, `:clear`, `:history`.
- C (C11, `gcc`) and C++ (C++20, `g++`) compile-and-run backends using the real
  compiler executables through `fork`/`execvp` with no shell.
- Per-language accumulated-source sessions with a generated `main`, rollback on
  compilation failure, diagnostics rewritten to `<repl>`.
- Multiline input detection and `... ` continuation prompts.
- Real-terminal line editing with a custom termios/ANSI editor: cursor
  movement, word/line deletion, history navigation, draft restore, multiline
  recall, Ctrl+L, Ctrl+C, Ctrl+D.
- Logical in-memory history (empty and consecutive duplicates skipped).
- `:clear` through a shared `terminal::clear_screen` utility with
  non-interactive safety.
- Unit, integration, and Python PTY tests.

### What is partial or limited

- History is in-memory only; it disappears when the REPL exits.
- Terminal rendering assumes one byte equals one column; wrapped lines,
  double-width characters, and terminal resizing are not handled.
- Compiled programs cannot read stdin (`/dev/null`); `scanf`/`std::cin` see
  EOF.
- Every submission recompiles and re-executes the entire accumulated program,
  so earlier side effects repeat.
- Source classification into prologue/body is heuristic (classes with methods,
  templates spanning submissions, etc.).
- Only C and C++ have working backends; ten other GCC frontends are catalogued
  and detected only.
- The process layer is POSIX-only; Windows has no process execution or raw-mode
  line editing.
- Syntax highlighting is implemented on feature branch `feature/syntax-highlighting`
  (PR #4) but not yet merged. No configuration file, persistent history, or
  sandbox exists.

### Open Pull Requests

None at the time of the audit. PR #1 and PR #2 are merged.

---

## Feature tracking

### Core REPL

| ID | Name | Status | Priority | Description | Dependencies | Implementation | Tests | PR | Known limitations |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| CORE-001 | Interactive startup | Completed and verified | P0 | Banner, default language selection, prompt | — | `src/main.cpp`, `src/repl/repl.cpp` | integration | #1/#2 history | None known |
| CORE-002 | Command parser | Completed and verified | P0 | `:` commands, argument parsing, unknown command | — | `src/repl/command.{h,cpp}` | unit, integration | baseline | Case-sensitive, no aliases beyond `:exit` |
| CORE-003 | Language selection and catalog | Completed and verified | P0 | Catalog, PATH detection, `:lang`, `:languages` | — | `src/languages/language.{h,cpp}` | unit, integration | baseline | Only C/C++ implemented |
| CORE-004 | Per-language sessions | Completed and verified | P0 | Independent accumulated source per language | CORE-003 | `src/session/session.{h,cpp}` | unit, integration | baseline | Heuristic definition placement |
| CORE-005 | Multiline input | Completed and verified | P1 | Continuation heuristic and `... ` prompt | CORE-001 | `src/repl/input.{h,cpp}` | unit, integration | baseline | Heuristic, not a parser |
| CORE-006 | Error rollback | Completed and verified | P0 | Failed compile restores session checkpoint | CORE-004 | `src/repl/repl.cpp`, `src/session/session.cpp` | unit, integration | baseline | Runtime failures keep source |
| CORE-007 | `:compile` / `:run` / `:reset` / `:status` | Completed and verified | P1 | Session controls and reporting | CORE-004 | `src/repl/repl.cpp` | integration | baseline | Whole-session compile/run |
| CORE-008 | `:clear` | Completed and verified | P2 | Display-only terminal clear | — | `src/util/terminal.{h,cpp}`, `src/repl/repl.cpp` | unit, integration, `clear_pty` | #1 | Windows path untested on Linux |

### Terminal and history

| ID | Name | Status | Priority | Description | Dependencies | Implementation | Tests | PR | Known limitations |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| TERM-001 | Raw-mode line editor and key bindings | Completed and verified | P0 | Editing, movement, deletion, Ctrl keys | — | `src/repl/line_editor.{h,cpp}`, `src/repl/line_buffer.{h,cpp}` | unit, `line_editing_pty` | #2 | POSIX terminals only; Windows fallback |
| TERM-002 | Logical in-memory history | Completed and verified | P1 | Whole submissions, dedup, multiline recall | TERM-001 | `src/repl/repl.cpp`, `src/repl/line_editor.cpp` | unit, `line_editing_pty` | #2 | Not persisted |
| TERM-003 | Persistent history | Not started | P1 | Save/restore history between runs in per-user config directory | TERM-002 | — | — | — | — |
| TERM-004 | History size limits and configuration | Not started | P2 | Bound history file/entries; configurable location | TERM-003 | — | — | — | — |
| TERM-005 | Display-width and UTF-8 rendering | Not started | P1 | Code-point vs display-column separation, double-width chars, combining marks | TERM-001 | — | — | — | Current cursor math uses bytes |
| TERM-006 | Wrapped-line rendering and cursor positioning | Not started | P1 | Correct redraw/cursor placement across multiple terminal rows | TERM-005 | — | — | — | Long lines misrender |
| TERM-007 | Terminal resize handling | Not started | P2 | Handle `SIGWINCH`/redraw on resize | TERM-006 | — | — | — | — |
| TERM-008 | Windows terminal line editing | Not started | P3 | Raw console editing or portable terminal backend | TERM-001 | — | — | — | Currently plain fallback |
| TERM-009 | Non-interactive fallback hardening | Completed and verified | P1 | Piped input uses plain prompt/getline | — | `src/repl/line_editor.cpp` | integration | #2 | None known |
| TERM-010 | Syntax highlighting | [~] In progress — implemented on feature branch, awaiting merge | P1 | Tokenize C/C++ input and render ANSI colors during interactive redraws | TERM-001 | `src/repl/highlighter.*`, `src/repl/line_editor.*` | unit, `highlighting_pty` | #4 | Per-line only; no cross-line comment/string state; display-width rendering still separate |

### Compiler infrastructure

| ID | Name | Status | Priority | Description | Dependencies | Implementation | Tests | PR | Known limitations |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| COMP-001 | Compiler discovery | Completed and verified | P0 | PATH search and executable validation | — | `src/languages/language.cpp` | unit, integration | baseline | Windows `.exe` path logic untested |
| COMP-002 | Argument-vector compilation | Completed and verified | P0 | Direct `execvp` invocation, no shell | COMP-001 | `src/compiler/compiler.cpp`, `src/util/process.cpp` | unit, integration | baseline | Fixed `-O0`, no extra flags |
| COMP-003 | Temporary source/build isolation | Completed and verified | P0 | Unique temp dirs, cleanup on all paths | — | `src/util/temp_dir.{h,cpp}` | unit, integration | baseline | No artifact caching |
| COMP-004 | Output capture and timeouts | Completed and verified | P0 | stdout/stderr files, 60 s compile / 5 s run timeout | COMP-002 | `src/util/process.cpp` | unit, integration | baseline | Fixed timeouts |
| COMP-005 | Diagnostic path rewriting | Completed and verified | P1 | Replace temp source path with `<repl>` | COMP-002 | `src/compiler/compiler.cpp` | integration | baseline | No line-number remapping |
| COMP-006 | Compiler version detection | Not started | P2 | Detect and display compiler version | COMP-001 | — | — | — | — |
| COMP-007 | Configurable compiler flags | Not started | P2 | Optimization, debug info, warnings | COMP-002 | — | — | — | — |
| COMP-008 | Build artifact caching | Not started | P3 | Avoid recompiling unchanged sessions | COMP-003 | — | — | — | — |

### Languages

| ID | Name | Status | Priority | Description | Dependencies | Implementation | Tests | PR | Known limitations |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| LANG-001 | C backend | Completed and verified | P0 | C11 compile and run | COMP-002 | `src/languages/language.cpp`, `src/session/session.cpp` | unit, integration | baseline | Heuristic source placement |
| LANG-002 | C++ backend | Completed and verified | P0 | C++20 compile and run | COMP-002 | `src/languages/language.cpp`, `src/session/session.cpp` | unit, integration | baseline | Classes with methods/templates need single block |
| LANG-003 | Fortran backend | Not started | P1 | Verify `gfortran`, implement build model | LANG-001, COMP-002 | — | — | — | — |
| LANG-004 | Objective-C backend | Not started | P2 | Verify `gcc -x objective-c` and runtime | LANG-001 | — | — | — | — |
| LANG-005 | Objective-C++ backend | Not started | P2 | Verify `g++ -x objective-c++` and runtime | LANG-002 | — | — | — | — |
| LANG-006 | D backend | Not started | P2 | Verify `gdc` | LANG-001 | — | — | — | — |
| LANG-007 | Ada backend | Not started | P2 | Verify `gnatmake`, build model | LANG-001 | — | — | — | — |
| LANG-008 | Go backend | Not started | P2 | Verify `gccgo`, package model | LANG-001 | — | — | — | — |
| LANG-009 | Modula-2 backend | Not started | P3 | Verify `gm2` | LANG-001 | — | — | — | — |
| LANG-010 | Rust backend | Not started | P3 | Verify `gccrs` | LANG-001 | — | — | — | — |
| LANG-011 | COBOL backend | Not started | P3 | Verify `gcobol` | LANG-001 | — | — | — | — |
| LANG-012 | ALGOL 68 backend | Not started | P3 | Verify `ga68` | LANG-001 | — | — | — | — |

### Execution model and I/O

| ID | Name | Status | Priority | Description | Dependencies | Implementation | Tests | PR | Known limitations |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| EXEC-001 | Whole-session compile-and-run | Completed and verified | P0 | Accumulated source model | CORE-004 | `src/session/session.cpp`, `src/repl/repl.cpp` | unit, integration | baseline | Repeats prior side effects |
| EXEC-002 | Interactive program stdin | Not started | P1 | Safe mode for child stdin with terminal restoration | EXEC-001, TERM-001 | — | — | — | — |
| EXEC-003 | Execution semantics investigation | Not started | P1 | Evaluate persistent process, separate units, incremental, JIT | EXEC-001 | — | — | — | — |
| EXEC-004 | Execution arguments and environment | Not started | P3 | Optional argv/env for programs | EXEC-002 | — | — | — | — |
| EXEC-005 | Process resource limits | Not started | P2 | CPU/memory limits, child cleanup | COMP-004 | — | — | — | — |

### Documentation, configuration, portability

| ID | Name | Status | Priority | Description | Dependencies | Implementation | Tests | PR | Known limitations |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| DOC-001 | Architecture documentation | Completed and verified | P1 | `docs/ARCHITECTURE.md` | — | `docs/ARCHITECTURE.md` | review | baseline | Kept in sync manually |
| DOC-002 | Full documentation set and roadmap | Implemented on feature branch, awaiting merge | P1 | This file plus supporting docs and ADRs | DOC-001 | `ROADMAP.md`, `docs/`, `CONTRIBUTING.md`, `CHANGELOG.md` | review | docs PR | — |
| CFG-001 | Configuration file and overrides | Not started | P2 | Compiler path, flags, default language, timeouts, history | — | — | — | — | — |
| PORT-001 | macOS validation | Not started | P2 | Build and test on macOS | — | — | — | — | — |
| PORT-002 | Windows process layer | Not started | P2 | Process creation, redirection, timeout | — | — | — | — | — |
| PORT-003 | Windows terminal backend | Not started | P3 | Console line editing and clear | TERM-008 | — | — | — | — |
| PERF-001 | Benchmarks and latency measurement | Not started | P3 | Measure compile/startup overhead before optimizing | — | — | — | — | — |
| SEC-001 | Threat model documentation | Completed and verified in this doc set | P1 | Clarify no sandboxing of user programs | — | `docs/SECURITY.md` | review | docs PR | No sandbox implemented |

---

## Phased development plan

### PHASE 0 — Project foundation and engineering discipline

**Objective:** stable, reproducible development environment and contribution
workflow.

**Tasks**

- [x] GitHub repository with preserved history (now public).
- [x] Protected `main`: pull requests required, force-push/deletions disabled.
- [x] Feature-branch workflow; branch names `feature/<slug>`,
      `docs/<slug>`, `fix/<slug>`.
- [x] Conventional, imperative commit subjects with small logical commits.
- [ ] Commit/PR/issue templates in `.github/`.
- [x] CMake builds (default, Debug, sanitizer).
- [x] Automated unit, integration, and PTY tests.
- [x] `.gitignore` covering build dirs and Python caches.
- [x] Document development and testing procedures (`CONTRIBUTING.md`,
      `docs/DEVELOPMENT.md`, `docs/TESTING.md`).

**Dependencies:** none.

**Acceptance criteria:** a clean clone builds with documented commands; the
documented test command runs all registered tests; every change reaches `main`
through a feature branch and PR.

**Required tests:** none beyond existing suite passing on a clean build.

**Potential problems:** branch protection requires a review; as sole owner the
maintainer may need an explicit admin bypass, which should be recorded in the
PR.

**Definition of completion:** templates and platform support documentation are
in place and the workflow is used consistently.

### PHASE 1 — Core REPL functionality

**Objective:** reliable interactive shell with commands, sessions, multiline
input, and error handling.

**Tasks**

- [x] Startup banner and prompt (`CORE-001`).
- [x] Command parsing and help (`CORE-002`).
- [x] Language catalog, selection, switching (`CORE-003`).
- [x] Exit handling (`:quit`, `:exit`, EOF).
- [x] Multiline continuation heuristic and `... ` prompt (`CORE-005`).
- [x] Per-language session creation, reset, status (`CORE-004`, `CORE-007`).
- [x] Compile-failure rollback (`CORE-006`).
- [x] In-memory logical history (`TERM-002`).
- [x] Terminal clearing (`CORE-008`).
- [ ] Edge-case test matrix for very long input, malformed multiline input,
      and terminal disconnection.

**Dependencies:** Phase 0.

**Acceptance criteria:** commands and source are distinguished reliably; failed
submissions leave sessions unchanged; EOF and Ctrl+C never corrupt state.

**Required tests:** unit tests for parser and continuation heuristic;
integration tests for commands, rollback, EOF; PTY tests for Ctrl+C/D.

**Potential problems:** the continuation heuristic is not a parser and can
misjudge unusual constructs; the compiler remains the final authority.

**Definition of completion:** all edge cases are covered by tests and no known
state-corruption path remains.

### PHASE 2 — Terminal experience

**Objective:** predictable interactive editing, history, and rendering.

**Priority order:** syntax highlighting (`TERM-010`) is implemented on PR #4
and awaiting merge, followed by persistent history (`TERM-003`), then
display-width-aware rendering (`TERM-005`/`TERM-006`/`TERM-007`).

**Tasks**

- [x] Raw-mode line editor and key bindings (`TERM-001`).
- [x] Logical history navigation, draft restore, multiline recall (`TERM-002`).
- [x] Non-interactive fallback (`TERM-009`).
- [~] `TERM-010` Syntax highlighting — implemented on branch
      `feature/syntax-highlighting`, PR #4, awaiting merge:
  - pure tokenizer module for C/C++ (keywords, types, literals, comments,
    preprocessor, numbers, punctuation);
  - ANSI color spans during interactive redraw only; disabled for non-TTY,
    `TERM=dumb`, and when `NO_COLOR` is set;
  - coloring kept out of `LineBuffer`;
  - unit tests for token spans and `highlighting_pty` tests for colored
    rendering/editing.
- [ ] `TERM-003` Persistent history:
  - per-user config directory (`$XDG_CONFIG_HOME/gcc-repl` or
    `~/.config/gcc-repl`, overridable for tests);
  - save on exit, load on startup, multiline format, skip empty and consecutive
    duplicates;
  - tolerate missing, unreadable, or corrupt files without failing startup;
  - preserve Up/Down behaviour.
- [ ] `TERM-004` History size limits and configurable location.
- [ ] `TERM-005` Display-width aware editing:
  - separate UTF-8 code points from terminal display columns;
  - wcwidth-style width table for wide/combining characters;
  - Backspace/Delete operate on code points, rendering on columns.
- [ ] `TERM-006` Wrapped-line rendering and cursor positioning.
- [ ] `TERM-007` Terminal resize handling (`SIGWINCH`, redraw).
- [ ] `TERM-008` Windows terminal support.

**Dependencies:** Phase 1.

**Acceptance criteria:** editing behaves correctly with long wrapped lines,
double-width characters, history recall, and resizing; persistent history
round-trips multiline entries and survives corrupt files; syntax highlighting
does not alter buffer contents or cursor position.

**Required tests:** unit tests for tokenizer, width calculation, and history
serialization; PTY tests for colored redraw, wrapped lines, wide characters,
resize, history persistence across two processes.

**Documentation requirements:** update `docs/TERMINAL.md`, ADR 0004 and a new
ADR for highlighting/persistent history if decisions change.

**Potential problems:** terminal capability differences; `SIGWINCH` handling
with raw mode; history file permissions.

**Definition of completion:** all listed PTY and unit tests pass on Linux, and
documented limitations are explicit.

### PHASE 3 — Compiler infrastructure

**Objective:** reliable, isolated compiler execution layer.

**Tasks**

- [x] Compiler discovery and executable validation (`COMP-001`).
- [x] Argument-vector invocation without shell (`COMP-002`).
- [x] Temporary directory isolation and cleanup (`COMP-003`).
- [x] Output capture, timeouts, exit handling (`COMP-004`).
- [x] Diagnostic path rewriting (`COMP-005`).
- [ ] Compiler version detection (`COMP-006`).
- [ ] Configurable flags and optimization levels (`COMP-007`).
- [ ] Build artifact caching (`COMP-008`).
- [ ] Platform-specific process implementation (`PORT-002`).

**Dependencies:** Phase 0.

**Acceptance criteria:** compiler failures, missing compilers, timeouts, and
cleanup are deterministic and tested; no shell is involved.

**Required tests:** unit process-runner tests; integration missing-compiler and
diagnostic tests; sanitizer run.

**Potential problems:** compiler output formats vary; caching must not hide
diagnostics.

**Definition of completion:** new flags/caching are covered by tests and
documented.

### PHASE 4 — C and C++ language support

**Objective:** reliable C11 and C++20 support within the documented wrapped-main
model.

**Tasks**

- [x] C11 compile-and-run (`LANG-001`).
- [x] C++20 compile-and-run (`LANG-002`).
- [x] Headers, functions, variables, loops, statements across submissions.
- [ ] Comprehensive C++ coverage tests: classes with methods, namespaces,
      templates, lambdas, references, exceptions.
- [ ] Replace or augment heuristic definition placement with a clearer
      documented classification, without pretending to be a full parser.
- [ ] Document supported syntax and failure modes.

**Dependencies:** Phase 1, Phase 3.

**Acceptance criteria:** documented examples compile and run; unsupported
patterns produce actionable diagnostics and are listed in docs.

**Required tests:** unit tests for classification; integration tests for each
documented syntax class.

**Potential problems:** C++ templates and out-of-line class methods cannot be
handled generally by source reordering.

**Definition of completion:** coverage matches the documented support matrix.

### PHASE 5 — Session and execution architecture

**Objective:** investigate and, where practical, improve execution semantics
beyond whole-session recompilation.

**Tasks**

- [?] Write `docs/EXECUTION-MODEL.md` comparing accumulated source, separate
      translation units, persistent child processes, shared libraries,
      incremental compilation, libgccjit, and other GCC-based options.
- [ ] Decide whether any improvement is reliably testable without breaking
      portability.
- [ ] Implement only accepted improvements behind tests.

**Dependencies:** Phase 3, Phase 4.

**Acceptance criteria:** a design document records trade-offs; any change
reduces repeated side effects without claiming full interpreter semantics.

**Required tests:** regression tests for session state, rollback, and output
ordering.

**Potential problems:** GCC has no stable C++ JIT API; libgccjit is C-only;
dynamic loading of shared objects has ABI/type-erasure complexity.

**Definition of completion:** design decision recorded as an ADR; accepted
increments shipped with tests.

### PHASE 6 — Program execution and input/output

**Objective:** allow interactive programs to read input safely.

**Tasks**

- [ ] Evaluate execution modes (e.g. explicit `:run-interactive` or prompt)
      that hand the terminal to the child with RAII restoration.
- [ ] Implement safe child stdin mode (`EXEC-002`) with timeouts preserved.
- [ ] Ensure Ctrl+C terminates the child, not the REPL, and restores terminal
      state.
- [ ] Document that default `:run` keeps `/dev/null` stdin.
- [ ] Optional argv/environment (`EXEC-004`).
- [ ] Resource limits (`EXEC-005`).

**Dependencies:** Phase 2 terminal layer, Phase 3 process layer.

**Acceptance criteria:** `scanf`/`std::cin` work only in the explicit
interactive mode; normal submissions never block on stdin; terminal is
restored after any child exit, signal, or timeout.

**Required tests:** PTY tests feeding input to a child, Ctrl+C during child
execution, timeout cleanup; integration tests for default EOF behavior.

**Potential problems:** child and parent sharing a terminal; signals and raw
mode; runaway children.

**Definition of completion:** interactive mode is documented, tested, and off
by default.

### PHASE 7 — Additional GCC language frontends

**Objective:** expand support one verified frontend at a time.

**Per-language checklist (no backend may skip steps):**

1. Verify compiler executable exists and report version.
2. Determine source extension, standard flags, linking/runtime requirements.
3. Determine whether the wrapped-main model applies or a different source
   generator is required.
4. Implement minimal compile-and-run.
5. Add unit/integration tests.
6. Update `docs/LANGUAGES.md` and roadmap status.
7. Only then set `implemented = true`.

**Suggested order:** Fortran (`LANG-003`), Objective-C (`LANG-004`),
Objective-C++ (`LANG-005`), D (`LANG-006`), Ada (`LANG-007`), Go (`LANG-008`),
Modula-2 (`LANG-009`), Rust (`LANG-010`), COBOL (`LANG-011`), ALGOL 68
(`LANG-012`).

**Dependencies:** Phase 3 and Phase 4 abstractions.

**Acceptance criteria:** each backend is merged separately with tests that run
when its compiler is present and skip cleanly when absent.

**Potential problems:** Fortran/Ada/Go have module/package/main conventions
that differ from C; compilers may be absent from CI.

**Definition of completion:** language marked supported only after its complete
documented workflow passes.

### PHASE 8 — Multi-language session management

**Objective:** richer session control while keeping language isolation.

**Tasks**

- [x] Independent sessions per language.
- [ ] `:sessions` listing, explicit session destruction, per-session compiler
      configuration.
- [ ] Research cross-language interoperability; do not promise variable sharing.

**Dependencies:** Phase 1, Phase 7.

**Acceptance criteria:** session commands are tested; switching never loses
unrelated sessions.

**Potential problems:** cross-language ABI sharing is out of scope without a
defined model.

**Definition of completion:** session management commands documented and tested.

### PHASE 9 — Configuration and customization

**Objective:** sensible configuration without a complex system.

**Tasks**

- [ ] Configuration file and environment overrides (`CFG-001`): compiler path,
      flags, default language, timeouts, history location/size, colors.
- [ ] Prompt customization and color settings.
- [ ] `NO_COLOR` and `TERM=dumb` handling across all colored output.

**Dependencies:** Phase 2, Phase 3.

**Acceptance criteria:** defaults work with no config file; malformed config is
reported gracefully; tests cover precedence.

**Potential problems:** scope creep; keep format minimal.

**Definition of completion:** documented config keys all have tests.

### PHASE 10 — Diagnostics and developer experience

**Objective:** clearer feedback from compiler and runtime.

**Tasks**

- [ ] Map generated source lines back to original submissions.
- [ ] Submission numbering in diagnostics.
- [ ] Compiler version in `:status`.
- [ ] Optional colored diagnostics.
- [ ] Verbose/debug modes.

**Dependencies:** Phase 3, Phase 4.

**Acceptance criteria:** diagnostics identify the originating submission where
feasible; mapping is tested.

**Potential problems:** generated prologue/main line offsets.

**Definition of completion:** mapping and display features tested and
documented.

### PHASE 11 — Security and isolation

**Objective:** explicit threat model; never claim sandboxing that does not
exist.

**Tasks**

- [x] Document that compiled programs are unsandboxed arbitrary code
      (`docs/SECURITY.md`).
- [x] Document argument-vector compiler invocation and temp-dir isolation.
- [ ] Resource limits (CPU/memory/process count) for children.
- [ ] Optional external sandbox integration research.

**Dependencies:** Phase 3, Phase 6.

**Acceptance criteria:** security docs match implementation; no unsupported
sandbox claims.

**Required tests:** tests for temp-dir permissions and cleanup; timeout kill
behavior.

**Potential problems:** POSIX resource limits are not a security boundary
against hostile code.

**Definition of completion:** limits are implemented and documented as
best-effort, or explicitly deferred.

### PHASE 12 — Portability

**Objective:** support Linux, macOS, and Windows honestly.

**Tasks**

- [x] POSIX/Linux build and tests.
- [ ] Validate macOS (`PORT-001`).
- [ ] Implement Windows process creation and redirection (`PORT-002`).
- [ ] Windows terminal backend (`PORT-003`, `TERM-008`).
- [ ] Cross-platform CI.

**Dependencies:** Phase 3, Phase 2.

**Acceptance criteria:** platform only marked supported after tests pass there.

**Potential problems:** no Windows/macOS runner available currently; POSIX code
must not silently compile on unsupported targets (`#error` exists in process
layer).

**Definition of completion:** CI proves each claimed platform.

### PHASE 13 — Performance and optimization

**Objective:** measure before optimizing.

**Tasks**

- [ ] Benchmarks for compilation latency and startup overhead (`PERF-001`).
- [ ] Investigate caching only after measurements.
- [ ] Avoid speculative optimizations.

**Dependencies:** Phase 3, Phase 5.

**Acceptance criteria:** benchmark exists; any optimization shows measured
improvement with tests unchanged.

**Potential problems:** optimization can complicate rollback semantics.

**Definition of completion:** benchmark documented and optimization decisions
recorded.

### PHASE 14 — Documentation and release readiness

**Objective:** understandable, installable releases.

**Tasks**

- [x] README build/run instructions.
- [x] Architecture, roadmap, contributing, testing, security docs (this task).
- [ ] Versioning policy and release checklist.
- [ ] Clean-install verification.
- [ ] Troubleshooting guide as issues accumulate.

**Dependencies:** ongoing.

**Acceptance criteria:** a new contributor can build, test, and submit a PR
using only repository docs.

**Definition of completion:** first tagged release follows the documented
checklist.

---

## Completed milestones

- **Milestone 1 — Foundation and C/C++ REPL:** initial history `07bf002`;
  C/C++ compile-and-run, sessions, multiline input, rollback, tests.
- **Milestone 2 — `:clear` (PR #1, merged `0ed84ea`):** shared terminal clear
  utility, PTY test, non-interactive safety.
- **Milestone 3 — Interactive line editing (PR #2, merged `22ed0a9`):**
  raw-mode editor, UTF-8-aware buffer, logical history, multiline recall, PTY
  tests, shared clear utility for Ctrl+L.
- **Milestone 4 — Documentation and roadmap (this PR):** complete doc set,
  ADRs, feature IDs, audited statuses, syntax highlighting registered as next
  terminal feature.
- **In progress (not merged) — Syntax highlighting (PR #4,
  `feature/syntax-highlighting`):** pure line lexer, ANSI rendering in the
  interactive editor, `NO_COLOR`/`TERM=dumb`/non-TTY disabling, unit and PTY
  tests passing on the branch. Awaiting review/merge.

---

## Next three recommended development tasks

1. **TERM-003 Persistent history** (`feature/persistent-history`): per-user
   XDG config path, safe load/save, multiline round-trip, corruption handling,
   PTY test across two processes.
2. **TERM-005/TERM-006 Terminal display-width rendering**
   (`feature/terminal-rendering`): separate code points from display columns,
   wrap-aware cursor placement, resize handling, PTY tests.
3. **EXEC-002 Interactive program stdin** and the **EXEC-003 execution
   semantics design document**, after evaluating the safest terminal-sharing
   mode (default `:run` stays `/dev/null`).

TERM-010 syntax highlighting is already implemented on PR #4 and awaits review
before its status can move to Completed and verified.

After those, evaluate **EXEC-002 interactive program stdin** and write the
**EXEC-003 execution semantics design document** before attempting larger
architectural changes.
