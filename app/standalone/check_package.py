#!/usr/bin/env python3
"""Checks the folder that people download, before anyone gets it.

  check_package.py <folder made by cmake --install>

It stops with an error when the app, its icon or one of the licence texts is missing or incomplete, or when
anything in the folder still has the name that the app had before. A Mac app also has to describe its files to
macOS, and to give a reason for each place that macOS asks about. In a Windows program it also checks that everything it needs from the system is part of every Windows 10
since version 1607, because our hosted builds run on a newer Windows and would not notice.
"""

import plistlib
import re
import struct
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPOSITORY = HERE.parents[1]
WINDOWS_LISTS = HERE / "windows10.txt"
LOGO = REPOSITORY / "app/logo"

# One phrase from the licence of each kind of code inside, and those that a licence asks for word for word.
THIRD_PARTY_PHRASES = [
    "used under the JUCE 9 Starter licence",
    "this software is based in part on the work of the Independent JPEG Group",
    "The FreeType Project",
    "Jean-loup Gailly",
    "HarfBuzz",
    "libpng",
    "Xiph.Org",
    "YaoYuan",
]

# The name before RibBit. In small letters only our code has it, and the identifier org.iconsequence.app.
OLD_NAME = re.compile("(?!iconsequence)(?i:iconsequence)")
# A path with at least two parts. Debug builds keep those of the computer that made them, also inside longer texts.
PATH = re.compile(r"""(?:(?<!\w)/|\b[A-Za-z]:[\\/]|\\\\)[^\s/\\"'<>|(),;:*?]+[/\\][^\s"'<>|(),;:*?]*""")


def stop(message):
    sys.exit(f"Package check: {message}")


def words(file):
    if not file.is_file():
        stop(f"{file.name} is missing from {file.parent}")
    return file.read_text(encoding="utf-8").split()


def check_texts(folder):
    for packed, original in {"LICENSE.txt": "LICENSE", "NOTICE.txt": "NOTICE"}.items():
        if words(folder / packed) != words(REPOSITORY / original):
            stop(f"{packed} is not the same text as {original}")
    third_party = " ".join(words(folder / "THIRD-PARTY-NOTICES.txt"))
    for phrase in THIRD_PARTY_PHRASES:
        if phrase not in third_party:
            stop(f"THIRD-PARTY-NOTICES.txt does not contain '{phrase}'")


def texts_in(data):
    """Everything that reads as text, with one byte for each letter or with two as Windows has it."""
    for text in re.findall(rb"[ -~]+", data):
        yield text.decode("ascii")
    for text in re.findall(rb"(?:[ -~]\0)+", data):
        yield text.decode("utf-16-le")


def without_repository(data):
    """A path ends at a space, so the folder of the repository goes first. Its name may have spaces and accents."""
    for folder in {str(REPOSITORY), REPOSITORY.as_posix()}:
        for coding in "utf-8", "utf-16-le":
            data = data.replace(folder.encode(coding), "/repository".encode(coding))
    return data


def check_name(folder):
    for file in sorted(folder.rglob("*")):
        if "iconsequence" in file.name.lower():
            stop(f"the file {file.name} still has the old name")
        for text in texts_in(without_repository(file.read_bytes())) if file.is_file() else ():
            if OLD_NAME.search(text) and OLD_NAME.search(PATH.sub("", text)):
                stop(f"{file.name} still has the old name in '{text}'")


def check_file_types(info):
    """macOS learns what our files are. It opens only songs with the app, and leaves files with the same ending to the
    program that has them now."""
    kinds = (REPOSITORY / "songfile/format/FileKind.h").read_text(encoding="utf-8")
    expected = {f"org.iconsequence.{kind}": [re.search(rf'FileKind {kind}File\{{"\.([a-z]+)"', kinds)[1]]
                for kind in ("song", "sound")}
    described = {each["UTTypeIdentifier"]: each["UTTypeTagSpecification"]["public.filename-extension"]
                 for each in info.get("UTExportedTypeDeclarations", [])}
    if described != expected:
        stop(f"macOS learns {described} from the app, but the endings are {expected}")
    opened = [(each.get("LSItemContentTypes"), each.get("LSHandlerRank"), each.get("CFBundleTypeExtensions"))
              for each in info.get("CFBundleDocumentTypes", [])]
    if opened != [(["org.iconsequence.song"], "Alternate", None)]:
        stop(f"the app may only open songs, and only as one program of several, not {opened}")


def check_reasons(info):
    """macOS asks before the app may see these places. Without a reason, its question says nothing about why."""
    for place, words_in_it in {"DesktopFolder": "on your Desktop", "DocumentsFolder": "in your Documents folder",
                               "DownloadsFolder": "in your Downloads folder", "RemovableVolumes": "on your USB drives",
                               "NetworkVolumes": "on your network drives"}.items():
        reason = info.get(f"NS{place}UsageDescription", "")
        if not reason.startswith(f"RibBit shows the folders and songs {words_in_it},"):
            stop(f"the reason for macOS to ask about {place} is '{reason}'")


class WindowsProgram:
    """Just enough of the format of Windows programs to list what one needs from the system, and to read its icon."""

    def __init__(self, file):
        self.data = file.read_bytes()
        header = self.number(0x3C)
        if self.data[:2] != b"MZ" or self.data[header : header + 4] != b"PE\0\0":
            stop(f"{file.name} is not a Windows program")
        section_count, optional_size = self.number(header + 6, "<H"), self.number(header + 20, "<H")
        self.optional = header + 24
        if self.number(self.optional, "<H") != 0x20B:
            stop(f"{file.name} is not a 64-bit program")
        first_section = self.optional + optional_size
        self.sections = [struct.unpack_from("<8xIIII", self.data, first_section + 40 * i) for i in range(section_count)]
        self.system_version = struct.unpack_from("<HH", self.data, self.optional + 48)

    def number(self, offset, kind="<I"):
        return struct.unpack_from(kind, self.data, offset)[0]

    def offset(self, address):
        for _, start, size, position in self.sections:
            if start <= address < start + size:
                return address - start + position
        stop(f"the program refers to the address {address:#x}, which is outside it")

    def text(self, address):
        start = self.offset(address)
        return self.data[start : self.data.index(b"\0", start)].decode("ascii")

    def functions(self, table):
        position = self.offset(table)
        while entry := self.number(position, "<Q"):
            yield f"#{entry & 0xFFFF}" if entry >> 63 else self.text((entry & 0x7FFFFFFF) + 2)
            position += 8

    def needs(self):
        """Every (system file, function), including those only loaded at their first use."""
        for directory, entry_size, name_at, table_at in ((1, 20, 12, 0), (13, 32, 4, 16)):
            address = self.number(self.optional + 112 + 8 * directory)
            if address == 0:
                continue
            entry = self.offset(address)
            while name := self.number(entry + name_at):
                for function in self.functions(self.number(entry + table_at)):
                    yield self.text(name).lower(), function
                entry += entry_size

    def resources(self, wanted):
        """The (name, data) of every resource of this kind. The tables are nested: kind, name, language."""
        address = self.number(self.optional + 112 + 8 * 2)
        if address == 0:
            return
        root = self.offset(address)

        def entries(table):
            table = root + (table & 0x7FFFFFFF)
            for i in range(self.number(table + 12, "<H") + self.number(table + 14, "<H")):
                yield struct.unpack_from("<II", self.data, table + 16 + 8 * i)

        for kind, names in entries(0):
            for name, languages in entries(names) if kind == wanted else ():
                for _, place in entries(languages):
                    start = self.offset(self.number(root + place))
                    yield name, self.data[start : start + self.number(root + place + 4)]


def windows_lists():
    """The system files we may use, and the functions in them that not every Windows 10 has."""
    files, too_new = set(), set()
    for line in WINDOWS_LISTS.read_text(encoding="utf-8").splitlines():
        kind, *rest = line.split("#")[0].split() or [None]
        if kind == "file":
            files.add(rest[0])
        elif kind == "too-new":
            too_new.add((rest[0], rest[1]))
    return files, too_new


def check_windows_program(file):
    program = WindowsProgram(file)
    needed = sorted(set(program.needs()))
    if not needed:
        stop(f"{file.name} seems to need nothing from Windows, so this check no longer works")
    allowed, too_new = windows_lists()
    problems = [f"{name} is not on the list of files that every Windows 10 has. The app needs it for: "
                + ", ".join(function for user, function in needed if user == name)
                for name in sorted({name for name, _ in needed} - allowed)]
    problems += [f"{function} in {name} is missing from older versions of Windows 10"
                 for name, function in needed if (name, function) in too_new]
    if program.system_version > (10, 0):
        problems.append(f"it asks for Windows {program.system_version[0]}.{program.system_version[1]}")
    if problems:
        stop(f"{file.name} may not start on Windows 10:\n  " + "\n  ".join(problems))
    print(f"{file.name} needs {len(needed)} functions from {len({n for n, _ in needed})} files, all in Windows 10")


def check_windows_icon(program):
    """Explorer and the taskbar show the first icon in a program, and JUCE takes the second for its windows."""
    icon = (LOGO / "RibBit.ico").read_bytes()
    entries = struct.iter_unpack("<8xII", icon[6 : 6 + 16 * struct.unpack_from("<H", icon, 4)[0]])
    ours = [icon[start : start + size] for size, start in entries]
    images = dict(program.resources(3))
    found = [[images.get(number) for number, in struct.iter_unpack("<12xH", sizes[6:])]
             for _, sizes in program.resources(14)]
    if found != [ours, ours]:
        stop("the program does not hold the icon RibBit.ico twice, with all its sizes")
    print(f"The icon is there in {len(ours)} sizes")


def check_mac_icon(info, resources):
    name = info.get("CFBundleIconFile", "")
    icon = resources / name
    if not icon.is_file() or icon.read_bytes() != (LOGO / "AppIcon.icns").read_bytes():
        stop(f"the icon of the app is '{name}', which is not our AppIcon.icns")


def main():
    if len(sys.argv) != 2:
        stop("give the folder to check")
    folder = Path(sys.argv[1])
    windows_app, mac_app = folder / "RibBit.exe", folder / "RibBit.app"
    if windows_app.is_file():
        check_windows_program(windows_app)
        check_windows_icon(WindowsProgram(windows_app))
    elif (mac_app / "Contents/MacOS/RibBit").is_file():
        info = plistlib.loads((mac_app / "Contents/Info.plist").read_bytes())
        check_file_types(info)
        check_reasons(info)
        check_mac_icon(info, mac_app / "Contents/Resources")
    else:
        stop(f"there is no app in {folder}")
    check_texts(folder)
    check_name(folder)
    print(f"{folder} is complete")


if __name__ == "__main__":
    main()
