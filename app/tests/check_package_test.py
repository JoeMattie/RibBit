"""Tests what app/standalone/check_package.py says about names and file types, without an app."""

import copy
import plistlib
import sys
import tempfile
import unittest
import unittest.mock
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
        self.refuses(b"RibBit\nCopyright 2026 Joe Mattie and the iConsequence contributors\r\n\r\n")

    def test_the_name_of_a_file(self):
        for name in "iConsequence.exe", "iconsequence.exe":
            with self.assertRaises(SystemExit, msg=name):
                self.check(b"", name)

    def test_what_nobody_sees_or_what_has_to_stay(self):
        self.check(b"\0N12iconsequence10AboutPanelE\0.?AVPage@PageView@iconsequence@@\0org.iconsequence.app\0")

    def test_paths_of_the_computer_that_built_the_app(self):
        for path in ("/home/me/iConsequence/build/iConsequence.dir/hb.cc", r"D:\iConsequence\build\hb.cc",
                     "D:/iConsequence/build/hb.cc", r"\\server\iConsequence\build\hb.cc"):
            for text in path, f"[Iterator = map<int, (lambda at {path}:130:45)>]", f"{path}:{path}":
                with self.subTest(text):
                    self.check(text.encode() + b"\0")
                    self.check(text.encode("utf-16-le") + b"\0\0")

    def test_a_repository_with_spaces_and_accents(self):
        folder = "/home/me/Mes développements/iConsequence"
        text = f"(lambda at {folder}/build/iConsequence.dir/hb.cc:130:45)"
        with unittest.mock.patch.object(check_package, "REPOSITORY", Path(folder)):
            self.check(text.encode() + b"\0")
            self.refuses(f"{text} Welcome to iConsequence".encode() + b"\0")

    def test_the_old_name_beside_a_path(self):
        path = "/home/me/iConsequence/build/hb.cc"
        for text in (f"{path} Welcome to iConsequence", f"iConsequence {path}", f"iConsequence: {path}",
                     f"{path}: iConsequence.exe is missing", f"Start iConsequence.exe, not {path}",
                     f"({path})iConsequence", f"{path} iConsequence {path}"):
            with self.subTest(text):
                self.refuses(text.encode() + b"\0")

    def test_what_only_looks_like_a_path(self):
        for text in ("/Help for iConsequence", "/Help for iConsequence/Mac", "/iConsequence", "and/or iConsequence",
                     "Sequencer/Synth/iConsequence"):
            with self.subTest(text):
                self.refuses(text.encode() + b"\0")


def own_info():
    own = (check_package.HERE / "Info.plist.in").read_text(encoding="utf-8")
    for name, value in {"song_ending": "rib", "sound_ending": "bit", "ICONSEQUENCE_PRODUCT_NAME": "RibBit"}.items():
        own = own.replace(f"@{name}@", value)
    return plistlib.loads(own.encode())


class CheckFileTypes(unittest.TestCase):
    def setUp(self):
        self.info = own_info()

    def refuses(self, change):
        info = copy.deepcopy(self.info)
        change(info)
        with self.assertRaises(SystemExit):
            check_package.check_file_types(info)

    def test_the_files_of_the_app(self):
        check_package.check_file_types(self.info)

    def test_another_ending(self):
        for kind in 0, 1:
            self.refuses(lambda info: info["UTExportedTypeDeclarations"][kind]["UTTypeTagSpecification"].update(
                {"public.filename-extension": ["iconseq"]}))
        self.refuses(lambda info: info["UTExportedTypeDeclarations"].pop())
        self.refuses(lambda info: info.pop("UTExportedTypeDeclarations"))

    def test_taking_over_the_files_of_other_programs(self):
        self.refuses(lambda info: info["CFBundleDocumentTypes"][0].update(LSHandlerRank="Default"))
        self.refuses(lambda info: info["CFBundleDocumentTypes"][0].pop("LSHandlerRank"))
        self.refuses(lambda info: info["CFBundleDocumentTypes"][0].update(CFBundleTypeExtensions=["rib"]))
        self.refuses(lambda info: info["CFBundleDocumentTypes"].append({"CFBundleTypeExtensions": ["bit"]}))

    def test_an_app_that_opens_no_files(self):
        self.refuses(lambda info: info.pop("CFBundleDocumentTypes"))


class CheckReasons(unittest.TestCase):
    def test_a_reason_for_each_place(self):
        info = own_info()
        check_package.check_reasons(info)
        reasons = [name for name in info if name.endswith("UsageDescription")]
        self.assertEqual(len(reasons), 5)
        for name in reasons:
            for change in {}, {name: "RibBit"}:
                with self.subTest(name, change=change), self.assertRaises(SystemExit):
                    check_package.check_reasons({**{k: v for k, v in info.items() if k != name}, **change})


if __name__ == "__main__":
    unittest.main()
