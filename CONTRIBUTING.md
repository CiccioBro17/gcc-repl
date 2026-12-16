# Contributing to GCC-REPL

Thanks for considering a contribution. This project values small, reliable
increments over large rewrites.

## Ground rules

- Use C++20, CMake, and the C++ standard library. Avoid new dependencies unless
  clearly justified.
- Prefer RAII and explicit resource ownership; avoid raw owning pointers.
- Do not commit directly to `main`. Every change goes through a feature branch
  and a Pull Request.
- Do not auto-merge Pull Requests or mark a roadmap feature complete before its
  PR is merged into `main`.
- Preserve existing behavior unless the change explicitly targets it; add tests
  for meaningful behavior changes.
- Never claim a test passed unless you ran it.

## Workflow

1. Create a branch from up-to-date `main`:
   - `feature/<short-slug>` for new behavior
   - `fix/<short-slug>` for bugs
   - `docs/<short-slug>` for documentation
2. Make small, logical commits with imperative subjects (e.g. `Add persistent
   history file loader`).
3. Build and run the full test suite (see `docs/TESTING.md`).
4. Update `ROADMAP.md` if you change feature status, add a limitation, or make
   an architectural decision. Add or amend an ADR under `docs/decisions/` when
   appropriate.
5. Open a Pull Request against `main`. Describe:
   - what changed and why,
   - implementation decisions and trade-offs,
   - tests actually executed,
   - known limitations.
6. Leave the PR open for review; do not merge it yourself unless explicitly
   authorized.

## Documentation sources

- `README.md` — user-facing overview and commands.
- `ROADMAP.md` — single source of truth for development direction and status.
- `docs/ARCHITECTURE.md` — source layout and core design.
- `docs/EXECUTION-MODEL.md` — compile/run semantics and alternatives.
- `docs/TERMINAL.md` — input editing and rendering.
- `docs/LANGUAGES.md` — language support matrix.
- `docs/SECURITY.md` — threat model and explicit non-guarantees.
- `docs/decisions/` — architecture decision records.

## Coding style

- Follow the surrounding style: 4-space indentation, `snake_case` functions,
  `PascalCase` types, trailing `_` on private data members.
- Keep each file focused on one responsibility.
- Warnings are enabled with `-Wall -Wextra -Wpedantic`; do not introduce new
  warnings.
- Keep terminal-dependent code separate from pure logic so it can be unit
  tested.

## Adding a language backend

Read `docs/LANGUAGES.md` first. Never mark a language `implemented` merely
because its compiler is installed. Each backend needs verified compiler
invocation, a minimal compile-and-run test, integration into the existing
`LanguageSpec`/`Session`/compiler layer, and documented limitations.
