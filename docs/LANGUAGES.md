# Language Support

The language catalog lives in `src/languages/language.cpp`. A catalog entry
only describes what could be supported; runtime availability is always detected
by searching `PATH`.

## Support matrix

| ID | Language | Compiler | Standard flag | Extra args | Status |
| --- | --- | --- | --- | --- | --- |
| `c` | C | `gcc` | `-std=c11` | — | Supported |
| `cpp` | C++ | `g++` | `-std=c++20` | — | Supported |
| `objc` | Objective-C | `gcc` | — | `-x objective-c` | Catalogued/detected only |
| `objcpp` | Objective-C++ | `g++` | — | `-x objective-c++` | Catalogued/detected only |
| `fortran` | Fortran | `gfortran` | — | — | Catalogued/detected only |
| `ada` | Ada | `gnatmake` | — | — | Catalogued/detected only |
| `go` | Go | `gccgo` | — | — | Catalogued/detected only |
| `d` | D | `gdc` | — | — | Catalogued/detected only |
| `modula2` | Modula-2 | `gm2` | — | — | Catalogued/detected only |
| `rust` | Rust | `gccrs` | — | — | Catalogued/detected only |
| `cobol` | COBOL | `gcobol` | — | — | Catalogued/detected only |
| `algol68` | ALGOL 68 | `ga68` | — | — | Catalogued/detected only |

Only `c` and `cpp` have `implemented = true`. Unimplemented or uninstalled
frontends are refused by `:lang` with an explanation; `:languages` shows
compiler detection and implementation status separately.

## Detection and defaults

- `find_executable` searches `PATH` (or accepts a path containing a separator),
  checks that the target is a regular executable file (`access(X_OK)` on POSIX;
  `.exe` suffix handling and existence check on Windows).
- The default language is the first usable entry in catalog order, so C is
  preferred and C++ is used if `gcc` is absent.
- Language IDs are lowercase and matched exactly.

## C backend

- Compiler: `gcc`, flag `-std=c11`, source extension `.c`, generated main
  declaration `int main(void)`.
- Headers, function definitions, globals, and statements across submissions
  work inside the wrapped-main model described in `docs/EXECUTION-MODEL.md`.
- Definition classification is heuristic: balanced blocks ending in `}` whose
  header ends with `)` go to the prologue; control-flow keywords and lambdas
  assigned to variables stay in `main`.

## C++ backend

- Compiler: `g++`, flag `-std=c++20`, source extension `.cpp`, generated main
  declaration `int main()`.
- Standard library and ordinary statements/declarations work across
  submissions.
- Limitations: class/struct definitions containing methods, templates that
  need to span submissions, and other constructs the heuristic misclassifies
  may need to be submitted as one balanced block.

## Adding a language backend

Before implementing:

1. Confirm the compiler executable exists on the target system and record its
   version.
2. Determine source extension, flags, and linking/runtime requirements.
3. Decide whether the wrapped-main model applies. Fortran programs, for
   example, have a `program` unit rather than a C-style `main`; Ada and Go
   have different build conventions.
4. Implement compilation through the existing argument-vector process layer.
5. Add compile-and-run tests that skip cleanly when the compiler is missing.
6. Update this matrix, `ROADMAP.md`, and limitations.
7. Only then set `implemented = true`.

Never mark a backend implemented because the compiler was merely detected.
