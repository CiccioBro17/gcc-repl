# GCC-REPL

A small interactive multi-language REPL driven by the GNU Compiler Collection.

The project is under active development. The current implementation covers an
interactive shell, a command system, and C/C++ compilation and execution.

## Build

```sh
cmake -S . -B build
cmake --build build
```

Run the REPL:

```sh
./build/gcc-repl
```

Debug and sanitizer builds:

```sh
cmake -S . -B build-debug -DCMAKE_BUILD_TYPE=Debug
cmake -S . -B build-san -DGCC_REPL_SANITIZE=ON
```

## Status

Only languages whose compiler frontend is both installed and implemented are
reported as usable. See `docs/ARCHITECTURE.md` for the execution model and
known limitations.
