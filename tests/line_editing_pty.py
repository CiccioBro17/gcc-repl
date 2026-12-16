#!/usr/bin/env python3
"""PTY tests for interactive line editing and history navigation.

Drives the real executable through a pseudo-terminal and checks what is
rendered and executed. Only the Python standard library is used.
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
CONTINUATION = b"... "
IDLE = b"\r\n" + PROMPT
IDLE_CONTINUATION = b"\r\n" + CONTINUATION

UP = "\x1b[A"
DOWN = "\x1b[B"
RIGHT = "\x1b[C"
LEFT = "\x1b[D"
HOME = "\x1b[H"
END = "\x1b[F"
DELETE = "\x1b[3~"
CTRL_A = "\x01"
CTRL_C = "\x03"
CTRL_D = "\x04"
CTRL_E = "\x05"
CTRL_K = "\x0b"
CTRL_L = "\x0c"
CTRL_U = "\x15"
CTRL_W = "\x17"


def history_listing(text):
    """Extract the :history output from a raw terminal transcript."""
    starts = [match.start() for match in re.finditer(r"\n  1  ", text)]
    if not starts:
        raise AssertionError(f"history listing not found in transcript:\n{text}")
    start = starts[-1]
    end = text.find("\r\ngcc-repl[c]>", start)
    return text[start : end if end >= 0 else len(text)]


class Terminal:
    """A REPL process attached to a fresh pseudo-terminal."""

    def __init__(self, binary):
        self.work = tempfile.mkdtemp(prefix="gcc-repl-edit-")
        self.master, slave = pty.openpty()
        # Syntax highlighting is covered by highlighting_pty.py; disable it
        # here so raw-output assertions stay independent of ANSI color codes.
        env = dict(os.environ, TMPDIR=self.work, NO_COLOR="1")
        self.proc = subprocess.Popen(
            [binary], stdin=slave, stdout=slave, stderr=slave, close_fds=True, env=env
        )
        os.close(slave)
        self.data = bytearray()
        self.transcript = bytearray()
        self.read_until(PROMPT)

    @property
    def text(self):
        return bytes(self.data).decode("utf-8", errors="replace")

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
                    f"timed out waiting for {token!r}; buffered={self.text!r}"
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

    def wait_idle(self):
        """Wait until the REPL has finished handling Enter and prompts again."""
        self.read_until(IDLE)

    def wait_continuation(self):
        self.read_until(IDLE_CONTINUATION)

    def mark(self):
        return len(self.transcript)

    def since(self, mark):
        return bytes(self.transcript[mark:]).decode("utf-8", errors="replace")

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


def test_history_navigation(term):
    term.send("#include <stdio.h>\r")
    term.wait_idle()
    term.send("int number = 10;\r")
    term.wait_idle()
    term.send('printf("%d\\n", number);\r')
    term.read_until(b"10\r\n")
    term.read_until(PROMPT)
    term.send(":status\r")
    term.read_until(b"Language:")
    term.wait_idle()

    # Up retrieves :status, which runs again.
    term.send(UP + "\r")
    term.read_until(b"Language:")
    term.wait_idle()

    # Up, Up retrieves the printf submission.
    term.send(UP + UP + "\r")
    term.read_until(b"10\r\n")
    term.read_until(PROMPT)

    # Pressing Down at the newest entry does nothing; Enter submits empty input.
    term.send(DOWN + DOWN + "\r")
    term.wait_idle()

    # Going past the oldest entry stops at the oldest entry.
    term.send(UP * 10)
    term.read_until(b"#include <stdio.h>")
    term.send("\r")
    term.wait_idle()

    # Empty submissions are not stored; consecutive duplicates are collapsed.
    mark = term.mark()
    term.send(":lang c\r")
    term.wait_idle()
    term.send(":lang c\r")
    term.wait_idle()
    term.send(":history\r")
    term.wait_idle()
    listing = history_listing(term.since(mark))
    if listing.count(":lang c") != 1:
        raise AssertionError(f"expected one :lang c entry, got:\n{listing}")
    if listing.count(":history") != 1:
        raise AssertionError(f"expected one :history entry, got:\n{listing}")
    if "  1  #include <stdio.h>" not in listing:
        raise AssertionError(f"history numbering looks wrong:\n{listing}")


def test_draft_restoration(term):
    term.send("#include <stdio.h>\r")
    term.wait_idle()
    term.send("int draft = 7;\r")
    term.wait_idle()

    # Type an unfinished line, browse history, then come back to the draft.
    term.send("int partial = ")
    term.send(UP)
    term.read_until("int draft = 7;")
    term.send(DOWN)
    term.read_until("int partial = ")
    term.send("5;\r")
    term.wait_idle()

    term.send('printf("%d\\n", partial);\r')
    term.read_until(b"5\r\n")
    term.read_until(PROMPT)

    # An empty draft is restored as an empty line.
    term.send(UP + DOWN + "\r")
    term.wait_idle()
    term.send('printf("alive\\n");\r')
    term.read_until(b"alive\r\n")
    term.read_until(PROMPT)


def test_cursor_insertion(term):
    term.send("#include <stdio.h>\r")
    term.wait_idle()
    term.send("int val = 1;")
    # Move the cursor before '1' and fix the value by inserting a digit.
    term.send(LEFT + LEFT + "4")
    term.read_until("int val = 41;")
    term.send("\r")
    term.wait_idle()
    term.send('printf("%d\\n", val);\r')
    term.read_until(b"41\r\n")
    term.read_until(PROMPT)

    # The cursor cannot leave the input.
    term.send(RIGHT * 5 + LEFT * 40 + "printf(\"edge\\n\");\r")
    term.read_until(b"edge\r\n")
    term.read_until(PROMPT)


def test_backspace_delete_home_end(term):
    term.send("#include <stdio.h>\r")
    term.wait_idle()

    # Delete a character in the middle of the line with the Delete key.
    term.send("int x = 55;")
    term.send(LEFT + LEFT + DELETE)
    term.read_until("int x = 5;")
    # Home, then prefix the line with 'static '.
    term.send(HOME + "static ")
    term.read_until("static int x = 5;")
    term.send("\r")
    term.wait_idle()
    term.send('printf("%d\\n", x);\r')
    term.read_until(b"5\r\n")
    term.read_until(PROMPT)

    # Home then End round-trip, using the alternate 1~/4~ sequences.
    term.send("int z = 9")
    term.send("\x1b[1~" + "\x1b[4~")
    term.send(";\r")
    term.wait_idle()
    term.send('printf("%d\\n", z);\r')
    term.read_until(b"9\r\n")
    term.read_until(PROMPT)

    # Backspace deletes the character before the cursor.
    term.send("int b = 7X;")
    term.send(LEFT + "\x7f")
    term.read_until("int b = 7;")
    term.send("\r")
    term.wait_idle()
    term.send('printf("%d\\n", b);\r')
    term.read_until(b"7\r\n")
    term.read_until(PROMPT)


def test_ctrl_keys(term):
    term.send("#include <stdio.h>\r")
    term.wait_idle()

    # Ctrl+U clears the line before the cursor.
    term.send("int junk = 99;" + CTRL_U)
    term.send("int ku = 3;\r")
    term.wait_idle()
    term.send('printf("ku=%d\\n", ku);\r')
    term.read_until(b"ku=3\r\n")
    term.read_until(PROMPT)

    # Ctrl+K deletes from the cursor to the end.
    term.send("int kk = 3;XXX")
    term.send(LEFT * 3 + CTRL_K)
    term.read_until("int kk = 3;\x1b[K")
    term.send("\r")
    term.wait_idle()
    term.send('printf("kk=%d\\n", kk);\r')
    term.read_until(b"kk=3\r\n")
    term.read_until(PROMPT)

    # Ctrl+W deletes the previous word.
    term.send("int ww = 5;" + CTRL_W)
    term.read_until("int ww = \x1b[K")
    term.send("6;\r")
    term.wait_idle()
    term.send('printf("ww=%d\\n", ww);\r')
    term.read_until(b"ww=6\r\n")
    term.read_until(PROMPT)

    # Ctrl+A moves to the start, Ctrl+E to the end.
    term.send("int ae = 2;" + CTRL_A + "static " + CTRL_E + "\r")
    term.read_until("static int ae = 2;")
    term.wait_idle()
    term.send('printf("ae=%d\\n", ae);\r')
    term.read_until(b"ae=2\r\n")
    term.read_until(PROMPT)

    # Ctrl+L clears the screen and redraws the prompt.
    term.send(CTRL_L)
    term.read_until(b"\x1b[2J\x1b[H")
    term.read_until(PROMPT)
    term.send('printf("after-clear\\n");\r')
    term.read_until(b"after-clear\r\n")
    term.read_until(PROMPT)


def test_ctrl_c_and_ctrl_d(term):
    term.send("#include <stdio.h>\r")
    term.wait_idle()

    # Ctrl+C cancels the current input without executing or storing it.
    term.send("int ugly = 1" + CTRL_C)
    term.read_until(b"^C\r\n")
    term.read_until(PROMPT)
    term.send('printf("clean\\n");\r')
    term.read_until(b"clean\r\n")
    term.read_until(PROMPT)

    mark = term.mark()
    term.send(":history\r")
    term.wait_idle()
    history = term.since(mark)
    if "ugly" in history:
        raise AssertionError(f"cancelled input leaked into history:\n{history}")

    # Ctrl+D deletes forward when the line is not empty.
    term.send("iint dd = 8;" + HOME + CTRL_D)
    term.read_until("int dd = 8;")
    term.send("\r")
    term.wait_idle()
    term.send('printf("dd=%d\\n", dd);\r')
    term.read_until(b"dd=8\r\n")
    term.read_until(PROMPT)

    # Ctrl+D on an empty line ends the session.
    term.send(CTRL_D)
    term.proc.wait(timeout=20)
    if term.proc.returncode != 0:
        raise AssertionError(f"exit code after Ctrl+D: {term.proc.returncode}")
    leftovers = os.listdir(term.work)
    if leftovers:
        raise AssertionError(f"temp files left behind: {leftovers}")


def test_multiline_history(term):
    term.send("#include <stdio.h>\r")
    term.wait_idle()
    term.send("int total = 0;\r")
    term.wait_idle()

    # Multiline loop across continuation prompts.
    term.send("for (int i = 1; i <= 3; ++i) {\r")
    term.wait_continuation()
    term.send("  total += i;\r")
    term.wait_continuation()
    term.send("}\r")
    term.wait_idle()

    term.send('printf("total=%d\\n", total);\r')
    term.read_until(b"total=6\r\n")
    term.read_until(PROMPT)

    # Up once recalls the printf line, Up again recalls the logical
    # multiline submission as one history entry.
    term.send(UP)
    term.read_until('printf("total=%d\\n", total);')
    term.send(UP)
    term.read_until(b"for (int i = 1; i <= 3; ++i) {")

    # Entering the recalled entry walks through its continuation lines, which
    # are prefilled with the remaining physical lines.
    term.send("\r")
    term.wait_continuation()
    term.read_until(b"total += i;")
    term.send("\r")
    term.wait_continuation()
    term.send("\r")
    term.read_until(b"total=6\r\n")
    term.read_until(PROMPT)

    # The multiline submission was stored once, not as three entries.
    mark = term.mark()
    term.send(":history\r")
    term.wait_idle()
    listing = history_listing(term.since(mark))
    expected = (
        "  3  for (int i = 1; i <= 3; ++i) {\r\n"
        "       total += i;\r\n"
        "     }\r\n"
        "  4  printf(\"total=%d\\n\", total);"
    )
    if expected not in listing:
        raise AssertionError(f"multiline entry not formatted as one logical entry:\n{listing}")


TESTS = [
    test_history_navigation,
    test_draft_restoration,
    test_cursor_insertion,
    test_backspace_delete_home_end,
    test_ctrl_keys,
    test_ctrl_c_and_ctrl_d,
    test_multiline_history,
]


def main() -> int:
    binary = sys.argv[1]
    failures = 0
    for test in TESTS:
        term = Terminal(binary)
        try:
            test(term)
            if test is not test_ctrl_c_and_ctrl_d:
                term.quit()
            print(f"line_editing_pty: {test.__name__} passed")
        except (AssertionError, TimeoutError, EOFError) as error:
            failures += 1
            print(f"line_editing_pty: FAIL {test.__name__}: {error}", file=sys.stderr)
            print(f"  buffered output: {term.text!r}", file=sys.stderr)
        finally:
            term.close()
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
