#!/usr/bin/env python3
"""Starts a packed app and checks that it is the build we think it is.

  check_app.py <folder with the app> --commit <commit> [--version <version>] [--picture <file.png>]

The app has to name exactly this commit and version, open its window and close it again, and draw its
page into the picture. It works on Windows and Mac, and needs no other file from the repository.
"""

import argparse
import subprocess
import sys
import tempfile
from pathlib import Path

LONGEST_START = 60  # Seconds. A first start is slow, but an app that hangs must not cost much time.


def stop(message):
    sys.exit(f"App check: {message}")


def program_in(folder):
    for program in folder / "iConsequence.exe", folder / "iConsequence.app/Contents/MacOS/iConsequence":
        if program.is_file():
            return program.resolve()
    stop(f"there is no app in {folder}")


def start(program, option):
    try:
        ended = subprocess.run([program, option], capture_output=True, text=True, timeout=LONGEST_START)
    except subprocess.TimeoutExpired:
        stop(f"{option} did not end within {LONGEST_START} seconds")
    if ended.returncode != 0:
        stop(f"{option} ended with code {ended.returncode}. {ended.stderr.strip()}")


def read_build_info(program):
    with tempfile.TemporaryDirectory() as folder:
        file = Path(folder, "build-info.txt")
        start(program, f"--build-info={file}")
        return dict(line.split("=", 1) for line in file.read_text(encoding="utf-8").splitlines())


def check_build(info, commit, version):
    if info["commit"] != commit:
        stop(f"it is made from commit {info['commit']}, not from {commit}")
    if info["changed"] != "no":
        stop("it is made from source with changes that are not in the commit")
    if version and info["version"] != version:
        stop(f"it is version {info['version']}, not {version}")


def main():
    parser = argparse.ArgumentParser(description="Starts a packed app and checks which build it is.")
    parser.add_argument("folder", type=Path)
    parser.add_argument("--commit", required=True, help="all 40 characters")
    parser.add_argument("--version", default="", help="not checked when empty")
    parser.add_argument("--picture", type=Path, help="where to save a picture of the page")
    wanted = parser.parse_args()

    program = program_in(wanted.folder)
    info = read_build_info(program)
    check_build(info, wanted.commit, wanted.version)
    start(program, "--open-and-close")
    if wanted.picture:
        start(program, f"--picture={wanted.picture.resolve()}")
        if not wanted.picture.is_file():
            stop("it drew no picture")
    print(f"The app starts and closes. It is version {info['version']}, commit {info['commit']}")


if __name__ == "__main__":
    main()
