#!/usr/bin/env python3
"""PTY test: :clear emits the ANSI clear sequence on a real terminal and
leaves the session, language and history untouched."""

import os
import pty
import select
import shutil
import subprocess
import sys
import tempfile
import time

PROMPT = b"gcc-repl[c]> "
# The terminal driver translates the newline printed on Enter into CRLF.
IDLE = b"\r\n" + PROMPT


def main() -> int:
    binary = sys.argv[1]
    work = tempfile.mkdtemp(prefix="gcc-repl-clear-")
    master, slave = pty.openpty()
    env = dict(os.environ, TMPDIR=work)
    proc = subprocess.Popen(
        [binary], stdin=slave, stdout=slave, stderr=slave, close_fds=True, env=env
    )
    os.close(slave)
    data = bytearray()

    def read_until(token: bytes, timeout: float = 15.0) -> None:
        deadline = time.monotonic() + timeout
        while True:
            index = data.find(token)
            if index >= 0:
                del data[: index + len(token)]
                return
            remaining = deadline - time.monotonic()
            if remaining <= 0:
                raise TimeoutError(f"timed out waiting for {token!r}; buffer={bytes(data)!r}")
            ready, _, _ = select.select([master], [], [], remaining)
            if not ready:
                continue
            try:
                chunk = os.read(master, 4096)
            except OSError:
                chunk = b""
            if not chunk:
                raise EOFError(f"REPL closed while waiting for {token!r}")
            data.extend(chunk)

    def send(text: str) -> None:
        os.write(master, text.encode())

    try:
        read_until(PROMPT)

        send(":clear\r")
        read_until(b"\x1b[2J\x1b[H")
        read_until(PROMPT)

        send("#include <stdio.h>\r")
        read_until(IDLE)

        send("int keep = 41;\r")
        read_until(IDLE)

        send('printf("keep=%d\\n", keep);\r')
        read_until(b"keep=41")
        read_until(PROMPT)

        # Clear again: state must survive.
        send(":clear\r")
        read_until(b"\x1b[2J\x1b[H")
        read_until(PROMPT)

        send(":status\r")
        read_until(b"Language:   c (C)")
        read_until(b"3 submission(s)")
        read_until(PROMPT)

        send(":history\r")
        read_until(b"int keep = 41;")
        read_until(PROMPT)

        send(":quit\r")
        proc.wait(timeout=15)
        if proc.returncode != 0:
            print(f"clear_pty: FAIL: exit code {proc.returncode}", file=sys.stderr)
            return 1
        leftovers = os.listdir(work)
        if leftovers:
            print(f"clear_pty: FAIL: temp files left behind: {leftovers}", file=sys.stderr)
            return 1
    except (TimeoutError, EOFError) as error:
        print(f"clear_pty: FAIL: {error}", file=sys.stderr)
        return 1
    finally:
        try:
            os.close(master)
        except OSError:
            pass
        if proc.poll() is None:
            proc.kill()
        shutil.rmtree(work, ignore_errors=True)

    print("clear_pty: all checks passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
