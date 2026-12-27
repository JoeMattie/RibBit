"""Tests share_tests.py the way build.yml uses it, with files as ctest writes them."""

import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).with_name("share_tests.py")
TESTS = ["layers", "songfile_tests", "app_synth_tests", "app_controls_tests", "a_test_from_today"]

PASSED = '<testcase name="{}" time="1.5" status="run"/>'
FAILED = '<testcase name="{}" time="1.5" status="fail"><failure message="Timeout"/></testcase>'
LEFT_OUT = '<testcase name="{}" time="0" status="notrun"><skipped message="SKIP_REGULAR_EXPRESSION_MATCHED"/></testcase>'
NO_PROGRAM = '<testcase name="{}" time="0" status="notrun"><skipped message="Unable to find executable"/></testcase>'


class ShareTests(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = Path(folder.name)
        self.build(TESTS)

    def build(self, tests):
        self.folder.joinpath("tests.json").write_text(json.dumps({"tests": [{"name": test} for test in tests]}))

    def ran(self, machine, *cases):
        self.folder.joinpath(f"ran-{machine}.xml").write_text(f"<testsuite>{''.join(cases)}</testsuite>")

    def run_script(self, command):
        return subprocess.run([sys.executable, SCRIPT, command, self.folder], capture_output=True, text=True)

    def shares(self):
        self.assertEqual(self.run_script("share").returncode, 0)
        return [self.folder.joinpath(f"share-{number}.txt").read_text().splitlines() for number in (1, 2, 3)]

    def accepts(self, text):
        done = self.run_script("check")
        self.assertEqual((done.returncode, done.stderr), (0, ""))
        self.assertIn(text, done.stdout)

    def refuses(self, reason):
        done = self.run_script("check")
        self.assertEqual(done.returncode, 1)
        self.assertIn(reason, done.stderr)
        self.assertIn(reason, done.stdout)  # Also in the report.

    def test_every_test_is_in_one_share_also_a_new_one(self):
        self.assertCountEqual(sum(self.shares(), []), TESTS)

    def test_the_slowest_tests_are_on_different_machines(self):
        for share in self.shares():
            self.assertEqual(len({"songfile_tests", "app_synth_tests", "app_controls_tests"}.intersection(share)), 1)

    def test_a_build_without_tests(self):
        self.build([])
        self.assertEqual(self.run_script("share").returncode, 1)
        self.assertEqual(self.run_script("check").returncode, 1)

    def test_what_was_shared_and_passed(self):
        for number, share in enumerate(self.shares(), 1):
            self.ran(number, *(PASSED.format(test) for test in share))
        self.accepts("All 5 tests of the build ran exactly once.** 5 passed, 0 left themselves out.")

    def three_machines(self, second):
        self.ran(1, PASSED.format("layers"), PASSED.format("songfile_tests"))
        self.ran(2, *second)
        self.ran(3, PASSED.format("app_controls_tests"), PASSED.format("a_test_from_today"))

    def test_a_test_that_left_itself_out(self):
        self.three_machines([LEFT_OUT.format("app_synth_tests")])
        self.accepts("4 passed, 1 left themselves out.")

    def test_a_missing_test(self):
        self.three_machines([])
        self.refuses("Did not run: app_synth_tests")

    def test_a_machine_without_an_answer(self):
        self.three_machines([])
        self.folder.joinpath("ran-3.xml").unlink()
        self.refuses("Did not run: a_test_from_today, app_controls_tests, app_synth_tests")

    def test_a_test_that_ran_on_two_machines(self):
        self.three_machines([PASSED.format("app_synth_tests"), PASSED.format("layers")])
        self.refuses("Ran too often, or is not in the build: layers")

    def test_a_test_that_the_build_does_not_have(self):
        self.three_machines([PASSED.format("app_synth_tests"), PASSED.format("an_old_test")])
        self.refuses("Ran too often, or is not in the build: an_old_test")

    def test_a_failure(self):
        self.three_machines([FAILED.format("app_synth_tests")])
        self.refuses("app_synth_tests on machine 2: Timeout")

    def test_a_test_without_its_program(self):
        self.three_machines([NO_PROGRAM.format("app_synth_tests")])
        self.refuses("app_synth_tests on machine 2: Unable to find executable")


if __name__ == "__main__":
    unittest.main()
