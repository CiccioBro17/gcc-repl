# Security and Isolation

This document states what GCC-REPL does and does not guarantee. It is a threat
model, not a claim of sandboxing.

## Core distinction

**Running arbitrary user code is inherently dangerous.** The REPL is a
convenience wrapper around a real compiler and real execution. Memory safety in
the REPL's own C++ implementation does not sandbox the compiled programs the
user chooses to run.

### What the REPL does protect against

- **Shell injection from source text or compiler paths**: compilers and
  generated binaries are launched with `fork` + `execvp` and explicit argument
  vectors. No shell command string is constructed from user input. The only
  shell used is the one that starts the REPL itself.
- **Accidental temporary file collisions**: each compile/run uses a fresh
  `mkdtemp` directory (mode `0700` on POSIX) under the system temporary
  directory; directories are removed recursively via RAII even on failure.
- **Unbounded hangs in compiled programs**: execution is killed after a
  hard-coded 5-second timeout (`SIGKILL`), and compilation after 60 seconds.
  Programs cannot consume the REPL's stdin because child stdin is `/dev/null`.
- **Command delivery failures**: an `O_CLOEXEC` pipe reports exec failures from
  child to parent; descriptors use close-on-exec where appropriate.

### What the REPL does NOT protect against

- **Malicious compiled programs**: user code runs with the REPL user's full
  privileges. It can read/write files, open sockets, spawn processes, consume
  memory/CPU within the timeout window, inspect the environment, etc.
- **Sandboxing**: there is no seccomp/landlock/container/job-object isolation,
  no filesystem or network restriction, and no memory/CPU rlimit beyond wall
  clock timeouts.
- **Resource exhaustion**: no memory limit, process limit, or output size
  limit is enforced; a child can emit large output until timeout. Compilation
  itself runs with the user's privileges.
- **Environment isolation**: children inherit the REPL's environment and
  working directory (changed to the temp directory for compile and run).
- **Trusted source**: there is no review or static analysis of submitted code.
- **Multi-user isolation**: history and temp files are per user/process only
  to the extent of filesystem permissions. History is currently memory-only.

## Compiler invocation safety

Compiler paths are resolved by searching `PATH` for an executable regular file
or using a caller-supplied path. This prevents accidental shell parsing but
does not protect against a compromised `PATH` or a malicious compiler binary;
standard POSIX executable trust applies.

## Temporary files

- Directories are created under `std::filesystem::temp_directory_path()`
  (`TMPDIR` respected) with `mkdtemp`, giving mode `0700` on POSIX.
- Source, compiler output, program output, and binaries live only for the
  duration of one operation.
- Windows fallback uses a random name and `create_directory`, but the process
  layer is not implemented on Windows yet.

## Recommendations for untrusted code

Run the entire REPL inside an appropriate sandbox (container, VM, separate
unprivileged account, OS sandbox) if executing untrusted submissions. Do not
describe GCC-REPL itself as a secure sandbox.

## Future work

- Optional POSIX resource limits for children (`EXEC-005`).
- Explicit threat-model review when adding persistent execution or interactive
  stdin modes.
