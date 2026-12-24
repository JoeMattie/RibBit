"""Builds the app tests that draw: build.py grid look ...

A build folder from an earlier run compiles only what has changed since. A fresh checkout gives every file a new date, so
those that still have the same content as in that build get an old one.
"""
import json
import os
import subprocess
import sys
from pathlib import Path

BUILD = Path("build/app-release")
LISTS = BUILD / "contents-of-earlier-builds"  # One for each program, because a run may build only some of them.
OLD = 1_577_836_800  # 2020-01-01


def contents():
    listed = subprocess.run(["git", "ls-files", "-s", "-z"], check=True, capture_output=True, text=True, encoding="utf-8")
    entries = (line.split("\t", 1) for line in listed.stdout.split("\0") if line)
    return {path: facts.split()[1] for facts, path in entries if not facts.startswith("160000")}


def give_old_dates():
    earlier = [json.loads(each.read_text(encoding="utf-8")) for each in sorted(LISTS.glob("*.json"))]
    if not earlier:
        print("No build from an earlier run.", flush=True)
        return
    changed = []
    for path, content in contents().items():
        if all(build.get(path) == content for build in earlier):
            os.utime(path, (OLD, OLD))
        else:
            changed.append(path)
    print(f"{len(changed)} files have changed since the last build:", *changed[:60], sep="\n  ", flush=True)


def main():
    programs = [f"app_{area}_tests" for area in sys.argv[1:]]
    give_old_dates()
    subprocess.run(["cmake", "--preset", "app-release", "-G", "Ninja", "-DCMAKE_C_COMPILER=cl",
                    "-DCMAKE_CXX_COMPILER=cl"], check=True)
    # -k 0 carries on after an error, so one paid run reports every problem.
    if subprocess.run(["cmake", "--build", str(BUILD), "--parallel", str(max(3, os.cpu_count())), "--target", *programs,
                       "--", "-k", "0"], check=False).returncode != 0:
        sys.exit("The build has failed.")
    # Only after a build that worked. Otherwise the next run would take an old object file for a new one.
    LISTS.mkdir(exist_ok=True)
    for program in programs:
        (LISTS / f"{program}.json").write_text(json.dumps(contents()), encoding="utf-8")


if __name__ == "__main__":
    main()
