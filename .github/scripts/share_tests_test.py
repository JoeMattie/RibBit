"""Tests share_tests.py the way build.yml uses it, with files as CMake and ctest write them."""

import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

import share_tests

SCRIPT = Path(__file__).with_name("share_tests.py")

# One program of each machine.
ONE, TWO, THREE, FOUR, FIVE = (own[0] for own in share_tests.PROGRAMS)
# The tests of a build, each with the program that it starts. A script starts none.
BUILD = {"layers": None, ONE: ONE, f"{ONE}_FilterTest": ONE, "windows_mp3": ONE, TWO: TWO, THREE: THREE, FOUR: FOUR,
         FIVE: FIVE, "tests_from_today": "tests_from_today"}
SHARES = [[ONE, f"{ONE}_FilterTest", "windows_mp3"], [TWO], [THREE], [FOUR], ["layers", FIVE, "tests_from_today"]]

PASSED = '<testcase name="{}" time="1.5" status="run"/>'
FAILED = '<testcase name="{}" time="1.5" status="fail"><failure message="Timeout"/></testcase>'
LEFT_OUT = ('<testcase name="{}" time="0" status="notrun">'
            '<skipped message="SKIP_REGULAR_EXPRESSION_MATCHED"/></testcase>')
NO_PROGRAM = '<testcase name="{}" time="0" status="notrun"><skipped message="Unable to find executable"/></testcase>'


class ShareTests(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = Path(folder.name)
        self.build(BUILD)

    def build(self, program_of, name="[=[{}]=]"):
        tests = [{"name": test} for test in program_of]
        self.folder.joinpath("tests.json").write_text(json.dumps({"tests": tests}))
        for test, program in program_of.items():
            command = self.folder.resolve() / "of" / program / f"{program}.exe" if program else Path(sys.executable)
            lists = self.folder / "of" / test
            lists.mkdir(parents=True, exist_ok=True)
            lists.joinpath("CTestTestfile.cmake").write_text(
                f'# CMake generated Testfile\nadd_test({name.format(test)} "{command.as_posix()}" "--of=\\"b\\"")\n'
                f'set_tests_properties({name.format(test)} PROPERTIES  LABELS "app")\n')

    def ran(self, machine, *cases):
        self.folder.joinpath(f"ran-{machine}.xml").write_text(f"<testsuite>{''.join(cases)}</testsuite>")

    def run_script(self, command):
        return subprocess.run([sys.executable, SCRIPT, command, self.folder], capture_output=True, text=True)

    def lines(self, kind):
        self.assertEqual(self.run_script("share").returncode, 0)
        return [self.folder.joinpath(f"{kind}-{number}.txt").read_text().splitlines() for number in range(1, 6)]

    def accepts(self, text):
        done = self.run_script("check")
        self.assertEqual((done.returncode, done.stderr), (0, ""))
        self.assertIn(text, done.stdout)

    def refuses(self, reason):
        done = self.run_script("check")
        self.assertEqual(done.returncode, 1)
        self.assertIn(reason, done.stderr)
        self.assertIn(reason, done.stdout)  # Also in the report.

    def test_every_test_runs_where_its_program_is_compiled(self):
        self.assertEqual(self.lines("share"), SHARES)
        self.assertEqual(self.lines("programs"), [[ONE], [TWO], [THREE], [FOUR], sorted([FIVE, "tests_from_today"])])

    def test_an_older_way_of_cmake_to_write_names(self):
        self.build(BUILD, name='"{}"')
        self.assertEqual(self.lines("share"), SHARES)

    def test_a_build_without_tests(self):
        self.build({})
        self.assertEqual(self.run_script("share").returncode, 1)
        self.assertEqual(self.run_script("check").returncode, 1)

    def test_what_was_shared_and_passed(self):
        for number, share in enumerate(self.lines("share"), 1):
            self.ran(number, *(PASSED.format(test) for test in share))
        self.accepts("All 9 tests of the build ran exactly once.** 9 passed, 0 left themselves out.")

    def five_machines(self, second):
        for number, share in enumerate(SHARES, 1):
            self.ran(number, *(PASSED.format(test) for test in share))
        self.ran(2, *second)

    def test_a_test_that_left_itself_out(self):
        self.five_machines([LEFT_OUT.format(TWO)])
        self.accepts("8 passed, 1 left themselves out.")

    def test_a_missing_test(self):
        self.five_machines([])
        self.refuses(f"Did not run: {TWO}")

    def test_a_machine_whose_programs_did_not_compile(self):
        self.five_machines([PASSED.format(TWO)])
        self.folder.joinpath("ran-5.xml").unlink()
        self.refuses(f"Did not run: {', '.join(sorted(SHARES[4]))}")

    def test_a_test_that_ran_on_two_machines(self):
        self.five_machines([PASSED.format(TWO), PASSED.format("layers")])
        self.refuses("Ran too often, or is not in the build: layers")

    def test_a_test_that_the_build_does_not_have(self):
        self.five_machines([PASSED.format(TWO), PASSED.format("an_old_test")])
        self.refuses("Ran too often, or is not in the build: an_old_test")

    def test_a_failure(self):
        self.five_machines([FAILED.format(TWO)])
        self.refuses(f"{TWO} on machine 2: Timeout")

    def test_a_test_without_its_program(self):
        self.five_machines([NO_PROGRAM.format(TWO)])
        self.refuses(f"{TWO} on machine 2: Unable to find executable")


if __name__ == "__main__":
    unittest.main()
