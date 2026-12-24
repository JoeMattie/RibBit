"""Tests how app/standalone/check_package.py looks for the name that the app had before, without an app."""

import sys
import tempfile
import unittest
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "standalone"))
import check_package  # noqa: E402


class CheckName(unittest.TestCase):
    def check(self, content, name="RibBit.exe"):
        with tempfile.TemporaryDirectory() as folder:
            Path(folder, name).write_bytes(content)
            check_package.check_name(Path(folder))

    def refuses(self, content, name="RibBit.exe"):
        with self.assertRaises(SystemExit) as refused:
            self.check(content, name)
        self.assertIn("iConsequence", str(refused.exception))

    def test_a_text_in_the_program(self):
        self.refuses(b"\x01\0Welcome to iConsequence\0\xff")
        self.refuses(b"\x01\0" + "iConsequence".encode("utf-16-le") + b"\0\0\xff")
        self.refuses(b"The iConsequence contributors\0")
        self.refuses(b"\0/Help for iConsequence\0")

    def test_the_name_of_a_file(self):
        for name in "iConsequence.exe", "iconsequence.exe":
            with self.assertRaises(SystemExit, msg=name):
                self.check(b"", name)

    def test_what_nobody_sees_or_what_has_to_stay(self):
        self.check(b"\0N12iconsequence10AboutPanelE\0.?AVPage@PageView@iconsequence@@\0org.iconsequence.app\0")
        self.check(b"RibBit\nCopyright 2026 Joe Mattie and the iConsequence contributors\r\n\r\n")
        self.check(b"\0/Users/me/iConsequence/build/Main.cpp.o\0D:\\iConsequence\\build\\RibBit.pdb\0")
        self.check(b"\0\\\\server\\iConsequence\\build\\RibBit.pdb\0")


if __name__ == "__main__":
    unittest.main()
