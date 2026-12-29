#!/usr/bin/env python3
"""Shares the test programs of a build among five machines, and checks afterwards that each test ran exactly once.

  share_tests.py share <folder>   writes programs-1.txt to programs-5.txt, with the programs that each machine compiles,
                                  and share-1.txt to share-5.txt, with the tests that it then runs, one in each line
  share_tests.py check <folder>   compares the build with what the machines ran, and prints a report in Markdown

The folder has tests.json, which is what "ctest --show-only=json-v1" says about the build. To share, it is the build
folder itself, and no test program needs to be there yet. For the check it also has ran-1.xml to ran-5.xml, which
"ctest --output-junit" wrote on the machines.
"""

import json
import re
import sys
import xml.etree.ElementTree as ElementTree
from collections import Counter, namedtuple
from pathlib import Path

# What each machine compiles and runs, so that all end at about the same time. From the runs for test releases 64 to 66,
# with four compilers and four tests at once. The first machine compiles less, because it has the two longest tests,
# clicks_tests and synth_tests. A program that is not here goes to the last machine.
PROGRAMS = [
    ["synth_tests", "clicks_tests", "live_tests", "sound_tests", "timing_tests"],
    ["app_files_tests", "app_sound_tests", "editing_tests"],
    ["app_controls_tests", "app_midi_tests", "songfile_tests", "endtoend_tests"],
    ["app_mixer_tests", "app_shell_tests", "app_songs_tests", "app_patterns_tests", "app_look_tests"],
    ["app_synth_tests", "app_grid_tests", "app_about_tests", "core_tests", "export_tests"],
]
# The matrix in build.yml has as many. If one of the two changes alone, the check fails.
MACHINES = range(1, len(PROGRAMS) + 1)

# A line in the files that CMake writes for ctest: add_test([=[windows_mp3]=] "D:/build/export/export_tests.exe" ...
# ctest itself does not name a program that is not there yet.
ADD_TEST = re.compile(r'^add_test\((?:\[=*\[|")(.+?)(?:\]=*\]|") "([^"]+)"', re.MULTILINE)

Ran = namedtuple("Ran", "test machine seconds result")
PASSED, LEFT_OUT = "passed", "left out"


def tests_of_build(folder):
    tests = [test["name"] for test in json.loads((folder / "tests.json").read_text(encoding="utf-8"))["tests"]]
    if not tests:
        sys.exit("The build has no tests")
    return tests


def programs_of_tests(folder):
    """Which program of the build a test starts. The other tests are scripts."""
    lists = [file.read_text(encoding="utf-8") for file in folder.rglob("CTestTestfile.cmake")]
    commands = {test: Path(command) for text in lists for test, command in ADD_TEST.findall(text)}
    return {test: command.stem for test, command in commands.items() if command.is_relative_to(folder.resolve())}


def share(tests, program_of):
    """The programs and the tests of each machine. All tests of a program go where it is compiled."""
    machine_of = {program: machine for machine, own in enumerate(PROGRAMS) for program in own}
    shares = [(set(), []) for _ in PROGRAMS]
    for test in tests:
        program = program_of.get(test)
        programs, own_tests = shares[machine_of.get(program, -1)]
        own_tests.append(test)
        if program:
            programs.add(program)
    return shares


def write_lines(file, lines):
    file.write_text("".join(f"{line}\n" for line in lines), encoding="utf-8", newline="\n")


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
            for machine in MACHINES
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
    for machine in MACHINES:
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
        for machine, (programs, own_tests) in zip(MACHINES, share(tests, programs_of_tests(folder))):
            write_lines(folder / f"programs-{machine}.txt", sorted(programs))
            write_lines(folder / f"share-{machine}.txt", own_tests)
    elif command == "check":
        ran = read_ran(folder)
        print("\n".join(report(tests, ran)))
        if found := list(problems(tests, ran)):
            sys.exit("\n".join(found))
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main(*sys.argv[1:]) if len(sys.argv) == 3 else sys.exit(__doc__)
