"""Tests what app/standalone/check_app.py accepts, without an app."""

import sys
import unittest
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "standalone"))
import check_app  # noqa: E402

COMMIT = "0123456789012345678901234567890123456789"


def build(**different):
    return {"version": "1.0.0-test.1", "commit": COMMIT, "changed": "no", **different}


class CheckBuild(unittest.TestCase):
    def refuses(self, info, reason):
        with self.assertRaises(SystemExit) as refused:
            check_app.check_build(info, COMMIT, "1.0.0-test.1")
        self.assertIn(reason, str(refused.exception))

    def test_the_wanted_build(self):
        check_app.check_build(build(), COMMIT, "1.0.0-test.1")
        check_app.check_build(build(version="0.1.0"), COMMIT, "")

    def test_changed_source(self):
        self.refuses(build(changed="yes"), "changes that are not in the commit")

    def test_another_commit(self):
        self.refuses(build(commit="unknown"), "made from commit unknown")
        self.refuses(build(commit=COMMIT[:7]), "made from commit 0123456,")

    def test_another_version(self):
        self.refuses(build(version="1.0.0-test.2"), "it is version 1.0.0-test.2")


if __name__ == "__main__":
    unittest.main()
