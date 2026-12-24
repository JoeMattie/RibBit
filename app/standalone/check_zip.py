#!/usr/bin/env python3
"""Looks into the zip for Windows before testers get it.

  check_zip.py <RibBit-...-Windows.zip>

It must hold one folder, RibBit, with the app and its licence texts, and nothing else. People unpack a new release
over the one before. A song, an export or a sound in the zip could then replace one of theirs, and with another name
for the folder, the new app would land beside their songs. It needs no other file from the repository.
"""

import sys
import zipfile
from pathlib import Path

PACKAGE = {f"RibBit/{name}" for name in ("RibBit.exe", "LICENSE.txt", "NOTICE.txt", "THIRD-PARTY-NOTICES.txt")}


def stop(message):
    sys.exit(f"Zip check: {message}")


def check(file):
    with zipfile.ZipFile(file) as opened:
        names = [name.replace("\\", "/") for name in opened.namelist()]
    if unwanted := sorted(set(names) - PACKAGE - {"RibBit/"}):
        stop(f"{file.name} must not hold {', '.join(unwanted)}")
    if missing := sorted(PACKAGE - set(names)):
        stop(f"{file.name} does not hold {', '.join(missing)}")
    if len(names) != len(set(names)):
        stop(f"{file.name} holds a file twice")


def main():
    if len(sys.argv) != 2:
        stop("give the zip to check")
    file = Path(sys.argv[1])
    check(file)
    print(f"{file.name} holds the folder RibBit with the app and its licence texts, and nothing else")


if __name__ == "__main__":
    main()
