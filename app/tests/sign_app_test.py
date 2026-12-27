"""Tests what app/mac/sign_app.py does with an app when signing works and when it does not. Every tool is a stand-in,
so it needs no Mac, certificate or network."""

import contextlib
import io
import json
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "mac"))
import sign_app  # noqa: E402

VERSION, COMMIT = "1.0.0-test.1", "0123456789abcdef0123456789abcdef01234567"
OWNER, TEAM, ACCOUNT, KEY = "Someone Private", "AB12CD34EF", "someone@example.org", "0123456789ABCDEF" * 2 + "01234567"
IDENTITY = f"Developer ID Application: {OWNER} ({TEAM})"
GOOD_BUILD = f"version={VERSION}\ncommit={COMMIT}\nchanged=no\n"

# What each tool says when all is well, found by the words that its command has.
ANSWERS = {
    "get-url": "git@github.com:someone/project.git\n",
    "fetch": "",
    "branch": "  origin/main\n",
    "find-identity": f'  1) {KEY[::-1]} "Apple Development: {OWNER} ({TEAM})"\n  2) {KEY} "{IDENTITY}"\n',
    "history": "Successfully received submission history.\n",
    "codesign": "",
    "ditto": "",
    "submit": json.dumps({"id": "1-2-3", "status": "Accepted"}),
    "log": json.dumps({"issues": [{"message": "The binary is not signed."}, {"message": f"Team {TEAM} is unknown."}]}),
    "staple": "",
    "validate": "",
    "spctl": f"RibBit.app: accepted\nsource=Notarized Developer ID\norigin={IDENTITY}\n",
}


class Fails(str):
    """What a tool says when it ends with an error."""


class SignApp(unittest.TestCase):
    def sign(self, builds=(GOOD_BUILD, GOOD_BUILD), profile="a-login", **different):
        """Returns the files of the app afterwards, what was printed, and the commands."""
        answers, builds, commands = {**ANSWERS, **different}, list(builds), []

        def tool(command, **_):
            command = [str(part) for part in command]
            commands.append(command)
            if command[1].startswith("--build-info="):
                Path(command[1].split("=", 1)[1]).write_text(builds.pop(0), encoding="utf-8")
                return subprocess.CompletedProcess(command, 0, "", "")
            word = next(word for word in answers if word in command)
            answer = answers[word]
            if isinstance(answer, Exception):
                raise answer
            if word in ("codesign", "staple"):  # Both change the app that they are given.
                Path(command[-1], "Contents", word).write_text("done", encoding="utf-8")
            told_as_error = word == "spctl" or isinstance(answer, Fails)
            return subprocess.CompletedProcess(command, int(isinstance(answer, Fails)),
                                               "" if told_as_error else answer, answer if told_as_error else "")

        with tempfile.TemporaryDirectory() as folder:
            app = Path(folder, "RibBit.app")
            (app / "Contents/MacOS").mkdir(parents=True)
            (app / "Contents/MacOS/RibBit").write_text("program", encoding="utf-8")
            printed = io.StringIO()
            with mock.patch.object(subprocess, "run", tool), contextlib.redirect_stdout(printed), \
                    mock.patch.dict(os.environ, {sign_app.PROFILE: profile}), \
                    mock.patch.object(sys, "argv", ["sign_app.py", str(app), VERSION, COMMIT]):
                try:
                    sign_app.main()
                except SystemExit as stopped:
                    print(stopped, file=printed)
            files = sorted(file.relative_to(folder).as_posix() for file in Path(folder).rglob("*") if file.is_file())
        return files, printed.getvalue(), commands

    def keeps_local_signature(self, reason, **different):
        files, printed, commands = self.sign(**different)
        self.assertEqual(files, ["RibBit.app/Contents/MacOS/RibBit"])
        self.assertIn(reason, printed)
        self.assertEqual(printed.count("\n"), 1, printed)
        self.assertTrue(printed.startswith("NOT SIGNED FOR OTHER MACS."), printed)
        for private in OWNER, TEAM, ACCOUNT, KEY:
            self.assertNotIn(private, printed)
        return [word for command in commands for word in command]

    def test_all_is_well(self):
        files, printed, commands = self.sign()
        self.assertEqual(files, [f"RibBit.app/Contents/{file}" for file in ("MacOS/RibBit", "codesign", "staple")])
        self.assertEqual(printed, "Signed for other Macs, and checked by Apple.\n")
        signing = next(command for command in commands if command[0] == "codesign")
        self.assertEqual(signing[1:-1], ["--force", "--sign", KEY, "--options", "runtime", "--timestamp"])

    def test_only_a_build_from_main(self):
        for reason, different in {
            "made from commit unknown": {"builds": [GOOD_BUILD.replace(COMMIT, "unknown")]},
            "changes that are not in the commit": {"builds": [GOOD_BUILD.replace("no", "yes")]},
            "it is version 1.0.0-test.1x": {"builds": [GOOD_BUILD.replace(VERSION, VERSION + "x")]},
            f"commit {COMMIT} is not on main": {"branch": ""},
            "does not get its main from GitHub": {"get-url": "/another/copy\n"},
            "Getting main from GitHub failed": {"fetch": Fails("no network")},
        }.items():
            with self.subTest(reason):
                self.assertNotIn("codesign", self.keeps_local_signature(reason, **different))

    def test_nobody_is_asked_for_a_signature_without_the_rest(self):
        for reason, different in {
            "no valid certificate": {"find-identity": ANSWERS["find-identity"].replace("Application", "Installer")},
            "does not name the login": {"profile": ""},
            "Logging in for Apple's check failed": {"history": Fails(f"No item found for {ACCOUNT}, team {TEAM}")},
        }.items():
            with self.subTest(reason):
                self.assertNotIn("codesign", self.keeps_local_signature(reason, **different))

    def test_what_can_go_wrong_later(self):
        too_long = subprocess.TimeoutExpired(["codesign", "--sign", KEY], 1)
        for reason, different in {
            "The timestamp service is not available": {"codesign": Fails("The timestamp service is not available.")},
            "Signing failed": {"codesign": Fails(f"{KEY}: no identity found\n{IDENTITY}: canceled")},
            "Signing took longer than 300 seconds": {"codesign": too_long},
            "made from commit unknown": {"builds": [GOOD_BUILD, GOOD_BUILD.replace(COMMIT, "unknown")]},
            "Apple's check failed. Error: Timeout": {"submit": Fails("Error: Timeout of 900s was reached")},
            "Apple's check took longer than 960 seconds": {"submit": too_long},
            "Apple's check gave an answer that cannot be read": {"submit": "<html>"},
            "Apple's check says Invalid. The binary is not signed.": {"submit": '{"id": "1", "status": "Invalid"}'},
            "Adding Apple's ticket failed": {"staple": Fails("Error 65")},
            "Checking Apple's ticket failed": {"validate": Fails("Error 65")},
            "this Mac does not see Apple's check": {"spctl": f"accepted\nsource=Developer ID\norigin={IDENTITY}\n"},
            "Asking this Mac failed": {"spctl": Fails(f"rejected\norigin={IDENTITY}\n")},
            "No such tool": {"ditto": FileNotFoundError(2, "No such tool")},
        }.items():
            with self.subTest(reason):
                self.keeps_local_signature(reason, **different)

    def test_a_tool_that_does_not_end(self):
        with self.assertRaises(sign_app.KeepLocalSignature) as stopped:
            sign_app.run("Waiting", sys.executable, "-c", "import time; time.sleep(60)", limit=0.5)
        self.assertEqual(str(stopped.exception), "Waiting took longer than 0.5 seconds")


if __name__ == "__main__":
    unittest.main()
