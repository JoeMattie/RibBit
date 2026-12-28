#!/usr/bin/env python3
"""Shares the tests of a build among three machines, and checks afterwards that each test ran exactly once.

  share_tests.py share <folder>   writes share-1.txt, share-2.txt and share-3.txt, with one test in each line
  share_tests.py check <folder>   compares the build with what the machines ran, and prints a report in Markdown

The folder has tests.json, which is what "ctest --show-only=json-v1" says about the build. For the check it also has
ran-1.xml, ran-2.xml and ran-3.xml, which "ctest --output-junit" wrote on the machines.
"""

import json
import sys
import xml.etree.ElementTree as ElementTree
from collections import Counter, namedtuple
from pathlib import Path

MACHINES = 3  # The matrix in build.yml has as many. If one of the two changes alone, the check fails.

# Seconds on a machine of GitHub with four tests at once, from a run on 2026-12-27. Only so that no machine waits long
# for another: a test that is missing here or has become slower still runs. The log of a run has the times of all tests.
SLOW = {
    "app_songs_tests_MouseTest": 54,
    "app_songs_tests_SongOnPageTest": 50,
    "app_midi_tests_MixOnPageTest": 42,
    "synth_tests": 40,
    "songfile_tests_RealFilesTest": 35,
    "app_grid_tests_RaisedNoteTest": 34,
    "app_controls_tests": 32,
    "app_controls_tests_MelodyTest": 30,
    "app_grid_tests": 29,
    "app_files_tests": 28,
    "songfile_tests_slow_failing_copies": 28,
    "app_files_tests_FilesPageTest": 27,
    "app_files_tests_RecoveredPlaceTest": 27,
    "songfile_tests_SpareCopiesTest": 25,
    "app_files_tests_OwnSoundsTest": 24,
    "songfile_tests": 23,
    "sound_tests": 22,
    "songfile_tests_slow_more_people": 21,
    "app_controls_tests_ChosenSoundTest": 20,
    "app_files_tests_RealDiskTest": 20,
}
OTHERS = 7

Ran = namedtuple("Ran", "test machine seconds result")
PASSED, LEFT_OUT = "passed", "left out"


def tests_of_build(folder):
    tests = [test["name"] for test in json.loads((folder / "tests.json").read_text(encoding="utf-8"))["tests"]]
    if not tests:
        sys.exit("The build has no tests")
    return tests


def share(tests):
    """The longest first, each to the machine with the least to do."""
    shares = [[] for _ in range(MACHINES)]
    seconds = [0] * MACHINES
    for test in sorted(tests, key=lambda test: -SLOW.get(test, OTHERS)):
        machine = seconds.index(min(seconds))
        shares[machine].append(test)
        seconds[machine] += SLOW.get(test, OTHERS)
    return shares


def result_of(case):
    if case.get("status") == "run":
        return PASSED
    if case.get("status") == "disabled":
        return LEFT_OUT
    reason = next((part.get("message") for part in case if part.tag in ("failure", "skipped")), "no result")
    # ctest also calls a test skipped when its program is missing.
    return LEFT_OUT if reason.startswith("SKIP_") else reason


def read_ran(folder):
    return [Ran(case.get("name"), machine, float(case.get("time")), result_of(case))
            for machine in range(1, MACHINES + 1)
            if (file := folder / f"ran-{machine}.xml").is_file()
            for case in ElementTree.parse(file).getroot().iter("testcase")]


def problems(tests, ran):
    wanted, found = Counter(tests), Counter(each.test for each in ran)
    if missing := wanted - found:
        yield f"Did not run: {', '.join(sorted(missing))}"
    if extra := found - wanted:
        yield f"Ran too often, or is not in the build: {', '.join(sorted(extra))}"
    for each in ran:
        if each.result not in (PASSED, LEFT_OUT):
            yield f"{each.test} on machine {each.machine}: {each.result}"


def report(tests, ran):
    found = list(problems(tests, ran))
    results = Counter(each.result for each in ran)
    yield (f"**Not every test ran once and passed.** The build has {len(tests)}." if found else
           f"**All {len(tests)} tests of the build ran exactly once.** "
           f"{results[PASSED]} passed, {results[LEFT_OUT]} left themselves out.")
    yield from ("", *(f"- {problem}" for problem in found), "", "| Machine | Tests | Seconds |", "|---|---|---|")
    for machine in range(1, MACHINES + 1):
        own = [each.seconds for each in ran if each.machine == machine]
        yield f"| {machine} | {len(own)} | {sum(own):.0f} |"
    yield from ("", "<details><summary>Every test, the slowest first</summary>", "",
                "| Test | Machine | Seconds | Result |", "|---|---|---|---|")
    for each in sorted(ran, key=lambda each: -each.seconds):
        yield f"| {each.test} | {each.machine} | {each.seconds:.1f} | {each.result} |"
    yield from ("", "</details>")


def main(command, folder):
    folder = Path(folder)
    tests = tests_of_build(folder)
    if command == "share":
        for number, part in enumerate(share(tests), 1):
            (folder / f"share-{number}.txt").write_text("\n".join(part) + "\n", encoding="utf-8", newline="\n")
    elif command == "check":
        ran = read_ran(folder)
        print("\n".join(report(tests, ran)))
        if found := list(problems(tests, ran)):
            sys.exit("\n".join(found))
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main(*sys.argv[1:]) if len(sys.argv) == 3 else sys.exit(__doc__)
