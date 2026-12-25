"""Tests what app/standalone/check_zip.py lets through to testers."""

import subprocess
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "standalone"))
import check_zip  # noqa: E402

PACKAGE = ["RibBit/RibBit.exe", "RibBit/LICENSE.txt", "RibBit/NOTICE.txt", "RibBit/THIRD-PARTY-NOTICES.txt"]


def with_zip(names, look):
    with tempfile.TemporaryDirectory() as folder:
        file = Path(folder, "RibBit-1.0.0-test.1-Windows.zip")
        with zipfile.ZipFile(file, "w") as made:
            for name in names:
                made.writestr(name, b"")
        return look(file)


class CheckZip(unittest.TestCase):
    def check(self, names):
        with_zip(names, check_zip.check)

    def refuses(self, names, reason):
        with self.assertRaises(SystemExit) as refused:
            self.check(names)
        self.assertIn(reason, str(refused.exception))

    def test_the_package(self):
        self.check(PACKAGE)
        self.check(["RibBit/", *PACKAGE])
        self.check([name.replace("/", "\\") for name in PACKAGE])  # From older versions of PowerShell.

    def test_what_belongs_to_a_person(self):
        for name in ("Songs/Bus.rib", "Exports/Bus.wav", "Sounds/Pads/Warm.bit", "Bus.rib", "Songs/", "Exports/", "Sounds/",
                     "songs/", "Songs\\Bus.rib"):
            with self.subTest(name):
                self.refuses([*PACKAGE, f"RibBit/{name}"], name.replace("\\", "/"))

    def test_another_folder(self):
        self.refuses([name.replace("RibBit/", "RibBit-1.0.0-test.1/", 1) for name in PACKAGE], "RibBit-1.0.0-test.1/")
        self.refuses([name.removeprefix("RibBit/") for name in PACKAGE], "LICENSE.txt")
        self.refuses([*PACKAGE, "Songs/Bus.rib"], "Songs/Bus.rib")
        self.refuses([*PACKAGE, "RibBit/../RibBit.exe"], "RibBit/../RibBit.exe")

    def test_something_missing(self):
        for missing in PACKAGE:
            with self.subTest(missing):
                self.refuses([name for name in PACKAGE if name != missing], missing)
        self.refuses([], "RibBit/RibBit.exe")

    def test_two_files_with_one_name(self):
        with self.assertWarns(UserWarning):
            self.refuses([*PACKAGE, PACKAGE[0]], "twice")


class Program(unittest.TestCase):
    """As the release run starts it. What counts there is the number that it ends with."""

    def run_with(self, *arguments):
        return subprocess.run([sys.executable, check_zip.__file__, *arguments], capture_output=True, text=True)

    def test_the_package(self):
        ended = with_zip(PACKAGE, self.run_with)
        self.assertEqual(ended.returncode, 0, ended.stderr)
        self.assertIn("nothing else", ended.stdout)

    def test_a_song_in_it(self):
        ended = with_zip([*PACKAGE, "RibBit/Songs/Bus.rib"], self.run_with)
        self.assertEqual(ended.returncode, 1)
        self.assertIn("RibBit/Songs/Bus.rib", ended.stderr)

    def test_no_zip(self):
        self.assertEqual(self.run_with().returncode, 1)
        self.assertNotEqual(self.run_with("no such.zip").returncode, 0)


if __name__ == "__main__":
    unittest.main()
