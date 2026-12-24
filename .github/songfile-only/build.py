"""Builds the storage tests: build.py release, or build.py address for the address check of the compiler.

A build folder from an earlier run compiles only what has changed since. A fresh checkout gives every file a new date, so
those that still have the same content as in that build get an old one.
"""
import json
import os
import shutil
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
BUILDS = {"release": Path("build/release"), "address": Path("build/address")}
LIST = "files-of-this-build.json"
OLD = 1_577_836_800  # 2020-01-01


def contents():
    listed = subprocess.run(["git", "ls-files", "-s", "-z"], check=True, capture_output=True, text=True, encoding="utf-8")
    entries = (line.split("\t", 1) for line in listed.stdout.split("\0") if line)
    return {path: facts.split()[1] for facts, path in entries if not facts.startswith("160000")}


def give_old_dates():
    lists = [folder / LIST for folder in BUILDS.values() if (folder / LIST).exists()]
    if not lists:
        print("No build from an earlier run.", flush=True)
        return
    earlier = [json.loads(each.read_text(encoding="utf-8")) for each in lists]
    changed = []
    for path, content in contents().items():
        if all(build.get(path) == content for build in earlier):
            os.utime(path, (OLD, OLD))
        else:
            changed.append(path)
    print(f"{len(changed)} files have changed since the last build:", *changed[:40], sep="\n  ", flush=True)


def options(kind):
    chosen = [f"-DCMAKE_PROJECT_iConsequence_INCLUDE={(HERE / 'only_storage.cmake').as_posix()}",
              f"-DSTORAGE_ONLY={os.environ.get('STORAGE_ONLY', '')}"]
    if shutil.which("cl"):
        chosen += ["-G", "Ninja", "-DCMAKE_C_COMPILER=cl", "-DCMAKE_CXX_COMPILER=cl"]
    if kind == "address":
        # Without optimization it builds faster, and every line keeps its own place.
        chosen += ["-DADDRESS_CHECK=ON", f"-DCMAKE_CXX_FLAGS_RELEASE={'/Od /Ob1 /DNDEBUG' if shutil.which('cl') else '-O1'}"]
        for library in ("doctest", "yyjson"):  # The first build has downloaded them.
            source = (BUILDS["release"] / "_deps" / f"{library}-src").resolve()
            if source.is_dir():
                chosen.append(f"-DFETCHCONTENT_SOURCE_DIR_{library.upper()}={source.as_posix()}")
    return chosen


def main():
    kind = sys.argv[1]
    folder = BUILDS[kind]
    if kind == "release":
        give_old_dates()
    subprocess.run(["cmake", "--preset", "release", "-B", str(folder), *options(kind)], check=True)
    carry_on = ["-k", "0"] if shutil.which("cl") else ["-k"]  # So that one paid run reports every error.
    build = ["cmake", "--build", str(folder), "--target", "songfile_tests", "--parallel", "3", "--", *carry_on]
    if subprocess.run(build, check=False).returncode != 0:
        sys.exit("The build has failed.")
    # Only after a build that worked. Otherwise the next run would take an old object file for a new one.
    (folder / LIST).write_text(json.dumps(contents()), encoding="utf-8")


main()
