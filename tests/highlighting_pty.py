#!/usr/bin/env python3
"""PTY tests for interactive syntax highlighting.

Drives the real executable through a pseudo-terminal and checks that ANSI
color sequences are emitted for C/C++ input, do not break editing/execution,
and are disabled by NO_COLOR or TERM=dumb. Only the Python standard library
is used.
"""

import os
import pty
import re
import select
import shutil
import subprocess
import sys
import tempfile
import time

PROMPT = b"gcc-repl[c]> "
CPP_PROMPT = b"gcc-repl[cpp]> "
CONTINUATION = b"... "
IDLE = b"\r\n" + PROMPT
IDLE_CPP = b"\r\n" + CPP_PROMPT
UP = "\x1b[A"
LEFT = "\x1b[D"
RIGHT = "\x1b[C"
BACKSPACE = "\x7f"

# SGR sequences used by the highlighter.
KEYWORD = "\x1b[1;34m"
TYPE = "\x1b[36m"
STRING = "\x1b[32m"
COMMENT = "\x1b[1;30m"
PREPROCESSOR = "\x1b[35m"
NUMBER = "\x1b[33m"
RESET = "\x1b[0m"

def strip_ansi(text):
    return re.sub(r"\x1b\[[0-9;?]*[A-Za-z]", "", text)


class Terminal:
    def __init__(self, binary, env_overrides=None, remove_env=()):
        self.work = tempfile.mkdtemp(prefix="gcc-repl-highlight-")
        self.master, slave = pty.openpty()
        env = dict(os.environ, TMPDIR=self.work, TERM="xterm-256color")
        env.pop("NO_COLOR", None)
        for name in remove_env:
            env.pop(name, None)
        if env_overrides:
            env.update(env_overrides)
        self.proc = subprocess.Popen(
            [binary], stdin=slave, stdout=slave, stderr=slave, close_fds=True, env=env
        )
        os.close(slave)
        self.data = bytearray()
        self.transcript = bytearray()
        self.read_until(PROMPT)

    def read_until(self, token, timeout=20.0):
        if isinstance(token, str):
            token = token.encode()
        deadline = time.monotonic() + timeout
        while True:
            index = self.data.find(token)
            if index >= 0:
                del self.data[: index + len(token)]
                return
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                raise TimeoutError(
                    f"timed out waiting for {token!r}; buffered={bytes(self.data)!r}"
                )
            ready, _, _ = select.select([self.master], [], [], remaining)
            if not ready:
                continue
            try:
                chunk = os.read(self.master, 4096)
            except OSError:
                chunk = b""
            if not chunk:
                raise EOFError(f"REPL closed while waiting for {token!r}")
            self.data.extend(chunk)
            self.transcript.extend(chunk)

    def send(self, text):
        os.write(self.master, text.encode())

    def mark(self):
        return len(self.transcript)

    def since(self, mark):
        return bytes(self.transcript[mark:]).decode("utf-8", errors="replace")

    def wait_idle(self, cpp=False):
        self.read_until(IDLE_CPP if cpp else IDLE)

    def quit(self):
        self.send(":quit\r")
        self.proc.wait(timeout=20)
        if self.proc.returncode != 0:
            raise AssertionError(f"exit code {self.proc.returncode}")
        leftovers = os.listdir(self.work)
        if leftovers:
            raise AssertionError(f"temp files left behind: {leftovers}")

    def close(self):
        try:
            os.close(self.master)
        except OSError:
            pass
        if self.proc.poll() is None:
            self.proc.kill()
            self.proc.wait(timeout=10)
        shutil.rmtree(self.work, ignore_errors=True)


def test_c_input_is_colored(term):
    term.send("int value = 42;")
    term.read_until(f"{NUMBER}42{RESET}")
    mark = term.mark()
    term.send("\r")
    term.wait_idle()
    output = term.since(0)
    if f"{TYPE}int{RESET}" not in output:
        raise AssertionError(f"expected colored type 'int': {output!r}")
    if f"{NUMBER}42{RESET}" not in output:
        raise AssertionError(f"expected colored number '42': {output!r}")
    if "int value = 42;" not in strip_ansi(output):
        raise AssertionError(f"input text not echoed intact: {output!r}")

    # The colored text still executes correctly.
    term.send("printf(\"%d\\n\", value);\r")
    term.read_until(b"42\r\n")
    term.read_until(PROMPT)


def test_editing_with_colors(term):
    term.send("#include <stdio.h>\r")
    term.wait_idle()

    # Fix a typo in the middle of a colored line.
    term.send("int x = 42X;")
    term.read_until(f"{NUMBER}42X{RESET}")
    mark = term.mark()
    term.send(LEFT + BACKSPACE)
    term.read_until(f"{NUMBER}42{RESET}")
    output = term.since(mark)
    if f"{TYPE}int{RESET}" not in output:
        raise AssertionError(f"expected colored redraw after edit: {output!r}")
    term.send("\r")
    term.wait_idle()

    term.send("printf(\"x=%d\\n\", x);\r")
    term.read_until(b"x=42\r\n")
    term.read_until(PROMPT)


def test_strings_comments_and_preprocessor(term):
    mark = term.mark()
    term.send("#include <stdio.h>\r")
    term.wait_idle()
    if f"{PREPROCESSOR}#include <stdio.h>{RESET}" not in term.since(mark):
        raise AssertionError("expected preprocessor color")
    mark = term.mark()
    term.send("printf(\"hi\\n\"); // greet\r")
    term.wait_idle()
    output = term.since(mark)
    if f"{STRING}\"hi\\n\"{RESET}" not in output:
        raise AssertionError(f"expected colored string literal: {output!r}")
    if f"{COMMENT}// greet{RESET}" not in output:
        raise AssertionError(f"expected colored comment: {output!r}")


def test_cpp_keywords(term):
    term.send(":lang cpp\r")
    term.wait_idle(cpp=True)
    mark = term.mark()
    term.send("class Widget { public: int n = 5; };\r")
    term.wait_idle(cpp=True)
    output = term.since(mark)
    if f"{KEYWORD}class{RESET}" not in output:
        raise AssertionError(f"expected C++ keyword color: {output!r}")
    if f"{KEYWORD}public{RESET}" not in output:
        raise AssertionError(f"expected C++ access specifier color: {output!r}")
    if f"{TYPE}int{RESET}" not in output:
        raise AssertionError(f"expected C++ type color: {output!r}")

    # Undo the class declaration so later input stays valid; empty input has no
    # effect on the session, so just reset the session.
    term.send(":reset\r")
    term.wait_idle(cpp=True)


def test_commands_are_not_colored(term):
    mark = term.mark()
    term.send(":status\r")
    term.read_until(b"Language:")
    term.wait_idle()
    output = term.since(mark)
    for code in (KEYWORD, TYPE, STRING, COMMENT, PREPROCESSOR, NUMBER):
        if code in output:
            raise AssertionError(f"unexpected color code in command line: {output!r}")


def test_history_recall_stays_colored(term):
    term.send("#include <stdio.h>\r")
    term.wait_idle()
    term.send("int recalled = 9;\r")
    term.wait_idle()
    mark = term.mark()
    term.send(UP)
    term.read_until(f"{TYPE}int{RESET}")
    output = term.since(mark)
    if "int recalled = 9;" not in strip_ansi(output):
        raise AssertionError(f"expected recalled line text: {output!r}")
    term.send("\x03")  # cancel the recalled line before :quit
    term.read_until(PROMPT)


def test_no_color_disables_colors():
    term = Terminal(sys.argv[1], env_overrides={"NO_COLOR": "1"})
    try:
        term.send("#include <stdio.h>\r")
        term.wait_idle()
        mark = term.mark()
        term.send("int plain = 7;\r")
        term.wait_idle()
        output = term.since(mark)
        for code in (KEYWORD, TYPE, STRING, COMMENT, PREPROCESSOR, NUMBER):
            if code in output:
                raise AssertionError(f"NO_COLOR still emitted {code!r}: {output!r}")
        term.send("printf(\"plain=%d\\n\", plain);\r")
        term.read_until(b"plain=7\r\n")
        term.read_until(PROMPT)
        term.quit()
        print("highlighting_pty: test_no_color_disables_colors passed")
    finally:
        term.close()


def test_term_dumb_disables_colors():
    term = Terminal(sys.argv[1], env_overrides={"TERM": "dumb"})
    try:
        mark = term.mark()
        term.send("int dumb = 3;\r")
        term.wait_idle()
        output = term.since(mark)
        if "\x1b[1;34m" in output or "\x1b[36m" in output or "\x1b[33m" in output:
            raise AssertionError(f"TERM=dumb still emitted colors: {output!r}")
        term.quit()
        print("highlighting_pty: test_term_dumb_disables_colors passed")
    finally:
        term.close()


TESTS = [
    test_c_input_is_colored,
    test_editing_with_colors,
    test_strings_comments_and_preprocessor,
    test_cpp_keywords,
    test_commands_are_not_colored,
    test_history_recall_stays_colored,
]


def main() -> int:
    binary = sys.argv[1]
    failures = 0
    for test in TESTS:
        term = Terminal(binary)
        try:
            test(term)
            term.quit()
            print(f"highlighting_pty: {test.__name__} passed")
        except (AssertionError, TimeoutError, EOFError, subprocess.TimeoutExpired) as error:
            failures += 1
            print(f"highlighting_pty: FAIL {test.__name__}: {error}", file=sys.stderr)
            print(f"  buffered output: {term.since(0)!r}", file=sys.stderr)
        finally:
            term.close()
    for test in (test_no_color_disables_colors, test_term_dumb_disables_colors):
        try:
            test()
        except (AssertionError, TimeoutError, EOFError, subprocess.TimeoutExpired) as error:
            failures += 1
            print(f"highlighting_pty: FAIL {test.__name__}: {error}", file=sys.stderr)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
