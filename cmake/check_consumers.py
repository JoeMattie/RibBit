"""Compile consumers of named C++ identifiers from the repo root after cmake --preset app.

For a shared interface change, include both old and new names. Check --plan
against the diff for implicit uses, macros and aliases. Add those targets with
--also. Reuse successful builds only for the same sources, preset and targets.
On the shared Mac give one worker the build, after release work, for example

    /tmp/iconsequence/slot.sh python3 cmake/check_consumers.py AppContext --also app_shell_tests

Run other required tests separately. This command only builds.
"""

import argparse
from collections import defaultdict
import json
import os
from pathlib import Path
import re
import subprocess


def consumers(symbols):
    pattern = re.compile(r"\b(?:" + "|".join(map(re.escape, symbols)) + r")\b")
    include = re.compile(r'^\s*#\s*include\s*["<]([^">]+)[">]', re.MULTILINE)
    users = defaultdict(set)
    matches = set()
    for folder in ("app", "core", "export", "songfile", "synth", "tests"):
        for source in Path(folder).rglob("*"):
            if source.suffix not in (".h", ".hpp", ".cpp", ".mm", ".inc"):
                continue
            text = source.read_text(encoding="utf-8")
            if pattern.search(include.sub("", text)):
                matches.add(source)
            # The umbrella header exposes every area to every app test. Follow
            # actual symbol references and fixture includes across that boundary.
            if source == Path("app/app.h"):
                continue
            for name in include.findall(text):
                for base in (source.parent, Path(), Path("app")):
                    users[Path(os.path.normpath(base / name))].add(source)

    pending = list(matches)
    while pending:
        for user in users[pending.pop()] - matches:
            pending.append(user)
            matches.add(user)
    return matches


def targets(commands, files):
    root = Path.cwd()
    tests_enabled = False
    for entry in commands:
        output = (entry.get("output") or entry["command"]).replace("\\", "/")
        match = re.search(r"CMakeFiles/([^/]+)\.dir/", output)
        if match and match[1].startswith("app_") and match[1].endswith("_tests"):
            tests_enabled = True
        source = Path(entry["file"]).resolve()
        if not source.is_relative_to(root) or source.relative_to(root) not in files:
            continue
        if not match:
            raise SystemExit(f"Cannot identify the target for {source}")
        yield match[1]
    if not tests_enabled:
        raise SystemExit("Reconfigure the app preset with -DICONSEQUENCE_BUILD_TESTS=ON")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("symbols", nargs="+", help="changed type or member names, including old names")
    parser.add_argument("--plan", action="store_true", help="print the build command only")
    parser.add_argument("--also", action="append", default=[], help="include another known consumer target")
    parser.add_argument("--covered", action="append", default=[], help="target already built on these sources with app")
    args = parser.parse_args()
    database = Path("build/app/compile_commands.json")
    if not database.exists():
        parser.error("configure the app preset first")
    selected = set(targets(json.loads(database.read_text()), consumers(args.symbols)))
    if not selected:
        parser.error("no compiled consumers found, check the names and app configuration")
    remaining = selected.union(args.also).difference(args.covered)
    if not remaining:
        print("All selected targets marked covered. No build requested.")
        return
    command = ["cmake", "--build", "--preset", "app", "--target", *sorted(remaining)]
    print(*command, flush=True)
    if not args.plan:
        raise SystemExit(subprocess.call(command))


if __name__ == "__main__":
    main()
