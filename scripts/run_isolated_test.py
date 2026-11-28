#!/usr/bin/env python3
"""Run a development test in an owned, disposable working directory."""

import argparse
import os
from pathlib import Path
import signal
import subprocess
import sys
import tempfile
import time


def validate_command(command):
    if not isinstance(command, (list, tuple)) or not command:
        raise ValueError("A nonempty test command is required")
    if any(not isinstance(value, str) or "\0" in value for value in command):
        raise ValueError("Test arguments must be strings without NUL characters")
    if not command[0] or not Path(command[0]).is_absolute():
        raise ValueError("The test executable must have an absolute path")
    return list(command)


def run(command, temporary_root=None):
    """Preserve child I/O and status; forward cancellation before cleanup."""
    command = validate_command(command)
    child = None
    received_signal = None
    kill_deadline = None
    handlers = {}

    def send_child(signum):
        if child is None:
            return
        try:
            if os.name == "posix":
                os.killpg(child.pid, signum)
            else:
                child.send_signal(signum)
        except ProcessLookupError:
            pass

    def cancel(signum, _frame):
        nonlocal received_signal, kill_deadline
        if received_signal is None:
            received_signal = signum
            kill_deadline = time.monotonic() + 5.0
        send_child(signum)

    with tempfile.TemporaryDirectory(prefix="teaql_test_", dir=temporary_root) as work:
        try:
            for signum in (signal.SIGINT, signal.SIGTERM):
                handlers[signum] = signal.signal(signum, cancel)
            child = subprocess.Popen(command, cwd=work, start_new_session=os.name == "posix")
            if received_signal is not None:
                send_child(received_signal)
            while True:
                try:
                    code = child.wait(timeout=0.2)
                    break
                except subprocess.TimeoutExpired:
                    if kill_deadline is not None and time.monotonic() >= kill_deadline:
                        send_child(signal.SIGKILL)
            return -received_signal if received_signal is not None else code
        finally:
            if child is not None:
                if received_signal is not None or child.poll() is None:
                    send_child(signal.SIGKILL)
                child.wait()
            for signum, handler in handlers.items():
                signal.signal(signum, handler)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--temporary-root", type=Path)
    parser.add_argument("command", nargs=argparse.REMAINDER)
    args = parser.parse_args(argv)
    command = args.command
    if command[:1] == ["--"]:
        command = command[1:]
    try:
        code = run(command, args.temporary_root)
    except (OSError, ValueError) as error:
        print(f"Isolated test could not start: {error}", file=sys.stderr)
        return 127
    if code < 0 and os.name == "posix":
        signum = -code
        signal.signal(signum, signal.SIG_DFL)
        os.kill(os.getpid(), signum)
    return code


if __name__ == "__main__":
    sys.exit(main())
