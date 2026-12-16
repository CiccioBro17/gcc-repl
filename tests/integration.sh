#!/usr/bin/env bash
# End-to-end tests: drive the gcc-repl executable through stdin.
set -u

BIN="${1:?usage: integration.sh path/to/gcc-repl}"
if [ ! -x "$BIN" ]; then
  echo "integration: binary not found or not executable: $BIN" >&2
  exit 1
fi

WORK="$(mktemp -d "${TMPDIR:-/tmp}/gcc-repl-it-XXXXXX")"
SANDBOX="$WORK/tmp"
mkdir -p "$SANDBOX"
trap 'rm -rf "$WORK"' EXIT

failures=0
tests=0

# Run the REPL with the given lines on stdin, output combined on stdout.
repl() {
  TMPDIR="$SANDBOX" "$BIN" 2>&1
}

# assert_contains <test-name> <output> <needle>
assert_contains() {
  local name="$1" output="$2" needle="$3"
  tests=$((tests + 1))
  if ! grep -qF -- "$needle" <<<"$output"; then
    failures=$((failures + 1))
    echo "FAIL [$name]: expected output to contain: $needle" >&2
    echo "----- output -----" >&2
    echo "$output" >&2
    echo "------------------" >&2
  fi
}

# assert_not_contains <test-name> <output> <needle>
assert_not_contains() {
  local name="$1" output="$2" needle="$3"
  tests=$((tests + 1))
  if grep -qF -- "$needle" <<<"$output"; then
    failures=$((failures + 1))
    echo "FAIL [$name]: expected output NOT to contain: $needle" >&2
  fi
}

have_gcc=0
have_gxx=0
command -v gcc >/dev/null 2>&1 && have_gcc=1
command -v g++ >/dev/null 2>&1 && have_gxx=1

# --- Startup, help, quit ---------------------------------------------------
out=$(printf ':help\n:quit\n' | repl)
assert_contains "startup banner" "$out" "gcc-repl 0.1.0"
assert_contains "help lists :lang" "$out" ":lang <id>"
assert_contains "help lists :run" "$out" ":run"

out=$(printf ':exit\n' | repl)
assert_contains "exit command" "$out" "gcc-repl 0.1.0"

# EOF without :quit exits cleanly.
out=$(printf 'int x = 1;\n' | repl; echo "status=$?")
assert_contains "eof exits cleanly" "$out" "status=0"

out=$(printf ':nonsense\n' | repl)
assert_contains "unknown command" "$out" "Unknown command"

# --- Language detection and switching ---------------------------------------
out=$(printf ':languages\n' | repl)
assert_contains "languages lists c" "$out" "c"
assert_contains "languages lists fortran" "$out" "fortran"

out=$(printf ':lang nope\n' | repl)
assert_contains "unknown language rejected" "$out" "Unknown language"

out=$(printf ':lang fortran\n' | repl)
assert_contains "unimplemented language rejected" "$out" "not implemented yet"

out=$(printf ':lang c\n:lang cpp\n:lang c\n' | repl)
assert_contains "switch back keeps session" "$out" "existing session"

# Missing compilers: nothing in PATH means no usable language.
out=$(printf ':languages\n:lang c\n:help\n:quit\n' | PATH=/nonexistent "$BIN" 2>&1)
assert_contains "no compiler found message" "$out" "No usable language"
assert_contains "missing compiler in :languages" "$out" "compiler not found"
assert_contains "repl still responds to commands" "$out" "Commands:"

if [ "$have_gcc" -eq 1 ]; then
  # --- C compilation and execution ------------------------------------------
  out=$(printf '#include <stdio.h>\nprintf("Hello from C!\\n");\n:quit\n' | repl)
  assert_contains "C hello" "$out" "Hello from C!"
  assert_contains "C prompt" "$out" "gcc-repl[c]>"

  # Accumulated state: the second submission uses a variable from the first.
  out=$(printf 'int counter = 5;\nprintf("counter=%%d\\n", counter);\n:quit\n' | repl)
  assert_contains "C accumulated source" "$out" "counter=5"

  # Multiline block (braces keep the prompt in continuation mode).
  out=$(printf 'int total = 0;\nfor (int i = 1; i <= 4; ++i) {\n  total += i;\n}\nprintf("total=%%d\\n", total);\n:quit\n' | repl)
  assert_contains "C multiline loop" "$out" "total=10"
  assert_contains "C continuation prompt" "$out" "..."

  # Top-level function definition is placed before main().
  out=$(printf 'int square(int x) {\n  return x * x;\n}\nprintf("sq=%%d\\n", square(9));\n:quit\n' | repl)
  assert_contains "C function definition" "$out" "sq=81"

  # Compilation failure keeps diagnostics and does not corrupt the session.
  out=$(printf 'int ok = 1;\nprintf("before error\\n");\nint broken = ;\nprintf("after error=%%d\\n", ok);\n:status\n:quit\n' | repl)
  assert_contains "C compile error diagnostics" "$out" "error:"
  assert_contains "C compile error points at <repl>" "$out" "<repl>:"
  assert_contains "C compile failure reported" "$out" "Compilation failed."
  assert_contains "C failed submission discarded" "$out" "Submission discarded"
  assert_contains "C session survives error" "$out" "after error=1"
  assert_contains "C session status excludes failed submission" "$out" "3 submission(s)"

  # Runtime failure: stderr and exit status are reported, source is kept.
  out=$(printf '#include <stdio.h>\nreturn 3;\n:quit\n' | repl)
  assert_contains "C exit status reported" "$out" "[process exited with status 3]"

  out=$(printf '#include <stdio.h>\nfprintf(stderr, "runtime-msg\\n");\n:quit\n' | repl)
  assert_contains "C runtime stderr forwarded" "$out" "runtime-msg"

  # :compile does not execute, :run executes existing source.
  out=$(printf '#include <stdio.h>\nprintf("ran-once\\n");\n:compile\n:quit\n' | repl)
  assert_contains "compile-only reports success" "$out" "Compilation succeeded."
  assert_contains "submission runs even before :compile" "$out" "ran-once"
  out=$(printf '#include <stdio.h>\nprintf("exec-count\\n");\n:compile\n:run\n:quit\n' | repl)
  count=$(grep -cF "exec-count" <<<"$out")
  tests=$((tests + 1))
  if [ "$count" -ne 2 ]; then
    failures=$((failures + 1))
    echo "FAIL [run executes existing source]: expected 2 executions, got $count" >&2
  fi

  # :reset discards source.
  out=$(printf '#include <stdio.h>\nprintf("gone-after-reset\\n");\n:reset\n:run\n:quit\n' | repl)
  assert_contains "reset clears session" "$out" "Nothing to run"
  count=$(grep -cF "gone-after-reset" <<<"$out")
  tests=$((tests + 1))
  if [ "$count" -ne 1 ]; then
    failures=$((failures + 1))
    echo "FAIL [reset removes old source]: expected the text once (first run), got $count" >&2
  fi

  # Infinite loop in user code is terminated by the execution timeout.
  out=$(printf 'for (;;) {}\n:quit\n' | repl)
  assert_contains "runtime timeout reported" "$out" "[execution timed out]"

  # --- Session isolation with C++ -------------------------------------------
  if [ "$have_gxx" -eq 1 ]; then
    out=$(printf ':lang cpp\n#include <iostream>\nint shared = 1;\nstd::cout << "cpp-echo " << shared << std::endl;\n:quit\n' | repl)
    assert_contains "C++ hello" "$out" "cpp-echo 1"
    assert_contains "C++ prompt" "$out" "gcc-repl[cpp]>"

    out=$(printf '%s\n' \
      ':lang c' \
      'int shared = 10;' \
      'printf("in-c=%d\n", shared);' \
      ':lang cpp' \
      '#include <iostream>' \
      'int shared = 20;' \
      'std::cout << "in-cpp " << shared << std::endl;' \
      ':lang c' \
      'printf("back-in-c=%d\n", shared);' \
      ':lang cpp' \
      'std::cout << "cpp-still " << shared << std::endl;' \
      ':quit' | repl)
    assert_contains "C uses its own variable" "$out" "in-c=10"
    assert_contains "C++ uses its own variable" "$out" "in-cpp 20"
    assert_contains "C session preserved" "$out" "back-in-c=10"
    assert_contains "C++ session preserved" "$out" "cpp-still 20"

    # C++ compile error rollback.
    out=$(printf ':lang cpp\n#include <iostream>\nint good = 1;\nstd::string broken = ;\nstd::cout << "cpp-ok " << good << std::endl;\n:quit\n' | repl)
    assert_contains "C++ compile error" "$out" "Compilation failed."
    assert_contains "C++ session survives error" "$out" "cpp-ok 1"

    # C++ top-level function definition.
    out=$(printf ':lang cpp\n#include <iostream>\nint twice(int v) {\n  return v * 2;\n}\nstd::cout << "twice=" << twice(21) << std::endl;\n:quit\n' | repl)
    assert_contains "C++ function definition" "$out" "twice=42"
  fi
fi

# --- :history and :status ---------------------------------------------------
out=$(printf ':status\nint x = 1;\n:history\n:quit\n' | repl)
assert_contains "history shows commands" "$out" ":status"

# --- :clear affects only the display ---------------------------------------
if [ "$have_gcc" -eq 1 ]; then
  out=$(printf ':clear\nint keep = 41;\nprintf("keep=%%d\\n", keep);\n:clear\n:status\n:history\n:quit\n' | repl)
  assert_contains "clear keeps session source" "$out" "keep=41"
  assert_contains "clear keeps language" "$out" "Language:   c (C)"
  assert_contains "clear keeps submissions" "$out" "2 submission(s)"
  assert_contains "clear keeps history" "$out" "int keep = 41;"
  assert_contains "clear explains unsupported pipe" "$out" "not an interactive terminal"
  assert_not_contains "clear writes no escapes when piped" "$out" "$(printf '\033')"
fi

# --- Temporary directory cleanup --------------------------------------------
tests=$((tests + 1))
leftovers=$(ls -A "$SANDBOX" 2>/dev/null | wc -l | tr -d ' ')
if [ "$leftovers" -ne 0 ]; then
  failures=$((failures + 1))
  echo "FAIL [temp cleanup]: $leftovers leftover entries in $SANDBOX" >&2
  ls -la "$SANDBOX" >&2
fi

if [ "$failures" -ne 0 ]; then
  echo "integration: $failures of $tests checks failed" >&2
  exit 1
fi
echo "integration: all $tests checks passed"
