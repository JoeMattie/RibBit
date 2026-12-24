"""Runs the storage tests with a time limit, and says as much as it can about a crash or a test that hangs.

A crash ends the program, so the tests after it would not run. They get a run of their own without the one that crashed,
up to three times. With --debugger, Microsoft's debugger prints the call stack.
"""
import argparse
import os
import re
import subprocess
import sys
import threading
import time
from pathlib import Path

DEBUGGER = Path(os.environ.get("ProgramFiles(x86)", "")) / "Windows Kits/10/Debuggers/x64/cdb.exe"
CRASHED = "test case CRASHED"


def heading(text):
    print(f"\n===== {text} =====", flush=True)


def stacks_of_running(process):
    """Where each thread of a program is that takes too long."""
    heading("Where it is")
    command = [str(DEBUGGER), "-pv", "-p", str(process.pid), "-lines", "-c", "~*kn 60; qd"]
    try:
        subprocess.run(command, stdin=subprocess.DEVNULL, timeout=60, check=False)
    except (OSError, subprocess.SubprocessError) as error:
        print("No call stack:", error, flush=True)


def run(program, options, limit, use_debugger):
    """The output and the result, which is None when the time was over."""
    process = subprocess.Popen([str(program), *options], cwd=program.parent, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    parts = []

    def pass_on():
        while part := os.read(process.stdout.fileno(), 65_536):
            parts.append(part)
            sys.stdout.buffer.write(part)
            sys.stdout.buffer.flush()

    reader = threading.Thread(target=pass_on, daemon=True)
    reader.start()
    try:
        result = process.wait(timeout=limit)
    except subprocess.TimeoutExpired:
        heading(f"STOPPED after {limit:.0f} seconds")
        if use_debugger:
            stacks_of_running(process)
        process.kill()
        result = None
    reader.join(timeout=10)
    return b"".join(parts).decode("utf-8", "replace").replace("\r\n", "\n"), result


def pattern(name):
    """In a filter, a comma would begin another name."""
    return name.replace(",", "*")


def guilty_test(output, result):
    """The test that ended the program or did not end. None when the program ran to its end."""
    if CRASHED in output:
        return re.findall(r"TEST CASE: +(.+)", output.split(CRASHED)[0])[-1].strip()
    if result is not None and "[doctest] Status:" in output:
        return None
    started = re.findall(r"^(.+?) \.\.\.", output, re.M)
    return started[-1].strip() if started else None


def in_debugger(program, name):
    # The app gives its folders random names, so it does not always do the same.
    for attempt in range(1, 6):
        heading(f"The debugger, attempt {attempt}: {name}")
        after_crash = ".lines -e; .lastevent; r; kn 100; .echo LOCALS; !for_each_frame dv /t /V; q"
        command = [str(DEBUGGER), "-hd", "-lines", "-c", f"sxi eh; g; {after_crash}", str(program), f"-tc={pattern(name)}"]
        try:
            done = subprocess.run(command, cwd=program.parent, stdin=subprocess.DEVNULL, capture_output=True, timeout=60,
                                  check=False)
        except (OSError, subprocess.SubprocessError) as error:
            print("No call stack:", error, flush=True)
            return
        output = done.stdout.decode("utf-8", "replace")
        if "Exit process" not in output:
            print(output[:60_000], flush=True)
            return
        print("It did not crash this time.", flush=True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("program", type=Path)
    parser.add_argument("--limit", type=float, default=60, help="seconds for all runs together")
    parser.add_argument("--debugger", action="store_true")
    parser.add_argument("--show", action="append", default=[], metavar="TEST",
                        help="runs this test once more and shows every check, because it can end early without a word")
    chosen = parser.parse_args()
    program = chosen.program.resolve()
    use_debugger = chosen.debugger and DEBUGGER.exists()
    if chosen.debugger and not use_debugger:
        print("There is no debugger at", DEBUGGER, flush=True)

    left = chosen.limit
    left_out = []
    failed = False
    for _ in range(4):
        heading("The tests without: " + "; ".join(left_out) if left_out else "All tests")
        options = ["-tce=" + ",".join(pattern(name) for name in left_out)] if left_out else []
        began = time.monotonic()
        output, result = run(program, options, left, use_debugger)
        left = max(15.0, left - (time.monotonic() - began))
        print(f"\nResult: {result}", flush=True)
        failed = failed or result != 0
        name = guilty_test(output, result) if result != 0 else None
        if name is None or name in left_out:
            break
        if use_debugger and result is not None:
            in_debugger(program, name)
        left_out.append(name)
    for name in chosen.show:
        heading(f"Every check of: {name}")
        run(program, ["-s", f"-tc={pattern(name)}"], 15.0, False)
    sys.exit(1 if failed else 0)


main()
