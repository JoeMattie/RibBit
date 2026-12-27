"""Tests which runs find_tested_run.py accepts, with answers as GitHub gives them."""

import contextlib
import io
import json
import os
import subprocess
import tempfile
import unittest
import unittest.mock
import zipfile
from pathlib import Path

import find_tested_run

TREE, OTHER_TREE = "a" * 40, "b" * 40
COMMIT = "c" * 40
HOME, FORK = {"id": 1}, {"id": 2}
LINK = "https://github.com/JoeMattie/RibBit/actions/runs/{}"


class FakeGitHub:
    """One green run of the tree, with the number 7, until a test changes something."""

    def __init__(self):
        self.runs = {}
        self.add(7)

    def add(self, number):
        self.runs[number] = {
            "run": {"path": ".github/workflows/build.yml", "status": "completed", "conclusion": "success",
                    "head_sha": COMMIT, "repository": HOME, "head_repository": HOME, "html_url": LINK.format(number)},
            "jobs": {name: "success" for name in find_tested_run.PARTS},
            "note": {"commit": COMMIT, "tree": TREE, "tests": 95}}
        return self.runs[number]

    def __call__(self, path):
        path = path.removeprefix("repos/JoeMattie/RibBit/actions/")
        if path == f"artifacts?name=Tested-{TREE}&per_page=100":
            return json.dumps({"artifacts": [{"id": 10 * number, "workflow_run": {"id": number}}
                                             for number in self.runs]}).encode()
        if path.startswith("artifacts?"):
            return b'{"artifacts": []}'
        kind, number, *rest = path.split("/")
        if kind == "artifacts" and rest == ["zip"]:
            packed = io.BytesIO()
            with zipfile.ZipFile(packed, "w") as file:
                file.writestr("tested.json", json.dumps(self.runs[int(number) // 10]["note"]))
            return packed.getvalue()
        run = self.runs[int(number)]
        if rest:
            return json.dumps({"jobs": [{"name": name, "conclusion": result}
                                        for name, result in run["jobs"].items()]}).encode()
        return json.dumps(run["run"]).encode()


class FindTestedRun(unittest.TestCase):
    def setUp(self):
        self.github = FakeGitHub()
        self.seven = self.github.runs[7]

    def search(self, tree=TREE):
        """What the script prints, and what it tells the release."""
        with tempfile.TemporaryDirectory() as folder:
            output = Path(folder, "output")
            output.touch()
            with (unittest.mock.patch.object(find_tested_run, "ask_github", self.github),
                  unittest.mock.patch.dict(os.environ, {"GITHUB_OUTPUT": str(output)}),
                  contextlib.redirect_stdout(io.StringIO()) as printed):
                find_tested_run.main("JoeMattie/RibBit", tree)
            return printed.getvalue(), output.read_text()

    def refuses(self, reason, tree=TREE):
        printed, told = self.search(tree)
        self.assertEqual(told, "")
        self.assertIn(reason, printed)
        self.assertIn(f"No green Windows run of the tree {tree} was found, so this run tests everything.", printed)

    def test_the_identical_tree(self):
        printed, told = self.search()
        self.assertEqual(told, f"tested_in={LINK.format(7)}\n")
        for part in LINK.format(7), COMMIT, TREE, "All 95 ran":
            self.assertIn(part, printed)

    def test_another_tree(self):
        self.refuses("", tree=OTHER_TREE)

    def test_a_run_that_built_another_tree_than_the_name_of_its_file_says(self):
        self.seven["note"]["tree"] = OTHER_TREE
        self.refuses(f"it built the tree {OTHER_TREE}")

    def test_a_run_that_built_another_commit_than_the_one_it_belongs_to(self):
        self.seven["run"]["head_sha"] = "d" * 40
        self.refuses(f"it built {COMMIT}, but GitHub names {'d' * 40}")

    def test_a_red_run(self):
        self.seven["run"]["conclusion"] = "failure"
        self.refuses("it ended with failure")

    def test_a_cancelled_run(self):
        self.seven["run"]["conclusion"] = "cancelled"
        self.refuses("it ended with cancelled")

    def test_a_run_that_was_started_again_and_has_not_ended(self):
        self.seven["run"].update(status="in_progress", conclusion=None)
        self.refuses("it ended with None")

    def test_a_run_with_one_part_missing(self):
        for part in find_tested_run.PARTS:
            with self.subTest(part):
                jobs = self.github.add(7)["jobs"]
                del jobs[part]
                self.refuses(f"it has no part called {part}")

    def test_a_run_with_one_part_skipped_or_cancelled(self):
        for result in "skipped", "cancelled", "failure", None:
            with self.subTest(result):
                self.seven["jobs"]["Tests 2 of 3"] = result
                self.refuses("not every part was a success")

    def test_a_run_of_a_fork(self):
        self.seven["run"]["head_repository"] = FORK
        self.refuses("it is from a fork")

    def test_a_run_of_a_fork_that_was_deleted(self):
        self.seven["run"]["head_repository"] = None
        self.refuses("The search failed")

    def test_a_run_of_another_workflow(self):
        self.seven["run"]["path"] = ".github/workflows/release.yml"
        self.refuses("it is a run of .github/workflows/release.yml")

    def test_a_run_without_tests(self):
        self.seven["note"]["tests"] = 0
        self.refuses("it ran no test")

    def test_a_note_without_the_number_of_tests(self):
        del self.seven["note"]["tests"]
        self.refuses("The search failed")

    def test_no_answer(self):
        for problem in subprocess.CalledProcessError(1, "gh"), subprocess.TimeoutExpired("gh", 30), FileNotFoundError():
            with self.subTest(problem):
                self.github = unittest.mock.Mock(side_effect=problem)
                self.refuses("The search failed")

    def test_an_answer_that_is_not_the_expected_one(self):
        for answer in b"", b"<html>", b"[]", b'{"message": "Not Found"}':
            with self.subTest(answer):
                self.github = unittest.mock.Mock(return_value=answer)
                self.refuses("The search failed")

    def test_a_good_run_after_a_bad_one(self):
        self.seven["run"]["conclusion"] = "failure"
        self.github.add(8)
        printed, told = self.search()
        self.assertEqual(told, f"tested_in={LINK.format(8)}\n")
        self.assertIn("Run 7 does not count: it ended with failure.", printed)


if __name__ == "__main__":
    unittest.main()
