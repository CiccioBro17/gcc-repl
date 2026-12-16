# ADR 0002 — Drive Real Compilers Through Argument Vectors

## Status

Accepted. Implemented in `src/util/process.cpp` and
`src/compiler/compiler.cpp` (`07bf002`).

## Context

The project must use real GCC frontends rather than embedding libraries or
building an interpreter. Compiler and program invocation must be safe against
shell metacharacters in user source text or paths, must capture output, and
must enforce timeouts without leaking processes or temporary files.

## Decision

- Launch compilers and generated executables with POSIX `fork` + `execvp` and
  an explicit argument vector. **Never construct a shell command string.**
- Redirect child stdin to `/dev/null` (unless an explicit input path is
  provided), and stdout/stderr to files inside a per-operation temporary
  directory.
- Use an `O_CLOEXEC` error pipe to report `chdir`/`exec` failures before the
  child exits.
- Parent polls `waitpid(WNOHANG)` until exit or timeout; on timeout send
  `SIGKILL`, reap the child, and report a timeout outcome.
- Enforce 60 seconds for compilation and 5 seconds for generated programs.
- Create working directories via RAII `TempDir` (`mkdtemp`, mode 0700 under the
  system temp directory) and remove them on every exit path.
- Rewrite the temporary source path in diagnostics to `<repl>`.

## Consequences

- No shell injection through source text or paths.
- Compiler/program behavior is isolated per operation; nothing persists on
  disk after the command completes.
- Compiled programs cannot read the REPL's stdin by default; interactive input
  needs a separate explicit mode (`EXEC-002`).
- The process layer is POSIX-only and `#error`s on Windows until a Windows
  implementation is written. `std::filesystem` and `TempDir` remain portable.

## Alternatives considered

- `std::system`/shell strings: rejected for quoting/injection and signal
  handling problems.
- `popen`: rejected because it only captures one direction and still uses a
  shell.
- Embedding GCC libraries: rejected to keep the driver model and avoid GCC
  internals/dependencies.
