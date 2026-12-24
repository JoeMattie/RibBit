#!/usr/bin/env python3
"""Collects the licences and notices of everyone else's code that is built into the app.

People who only download the app never see JUCE's folders, so the texts have to travel with it. JUCE
lists the code it bundles, but not the licence texts, in JUCE.spdx.json. This reads that list from the
JUCE version that is checked out and gathers, for each part inside the JUCE modules we build:

  - its licence, notice, author and patent files, in full and at any depth
  - every notice inside its source files, because some parts contain code from yet other projects

The libraries that do not come with JUCE are named one by one, with --library.

It stops with an error rather than leave anything out. CMake runs it on every configure.
"""

import argparse
import json
import re
import sys
from collections import defaultdict
from pathlib import Path

LICENCE_FILE = re.compile(r"licen[cs]e|copying|notice|authors|patents|^ftl\.txt$", re.IGNORECASE)
SOURCE_SUFFIXES = {".c", ".cc", ".cpp", ".h", ".hh", ".hpp", ".inl", ".s"}
COMMENT = re.compile(r"(?:/\*.*?\*/[ \t]*\n?[ \t]*)+|(?:^[ \t]*//[^\n]*\n)+", re.DOTALL | re.MULTILINE)
LEGAL = re.compile(r"copyright|\(c\) *\d{4}|licen[cs]e|public domain|permission", re.IGNORECASE)
COPYRIGHT_LINE = re.compile(r"^(portions |modified |modifications )?(copyright|\(c\)|©)", re.IGNORECASE)
WHOLE_COPYRIGHT_LINE = re.compile(r"\d{4}.*[A-Za-z]{3}.*(?<![,&])(?<!\bby)(?<!\band)$", re.IGNORECASE)
LICENCE_FILE_NAMED_IN_NOTICE = re.compile(r"\blicense, (\w+\.TXT)\b", re.IGNORECASE)
LONG_COMMENT = 5000

# Sentences that a licence asks for word for word.
REQUIRED_SENTENCES = {
    "jpeglib": "this software is based in part on the work of the Independent JPEG Group",
    "PlutoVG": "Portions of this software are copyright © 1996-2020 The FreeType Project "
    "(www.freetype.org). All rights reserved.",
}


def stop(message):
    sys.exit(f"Third-party notices: {message}")


def find_parts(spdx, modules, left_out):
    """The packages bundled inside these JUCE modules, without the ones we do not build."""
    packages = {package["SPDXID"]: package for package in spdx["packages"]}
    names = {package["name"] for package in packages.values()}
    for module in modules:
        if module not in names:
            stop(f"JUCE's list has no module called {module}")

    parts = []
    for relation in spdx["relationships"]:
        owner = packages.get(relation["spdxElementId"], {}).get("name")
        other = packages.get(relation["relatedSpdxElement"])
        if owner not in modules or other is None:
            continue
        if relation["relationshipType"] == "DEPENDS_ON" and other["name"] not in modules:
            stop(f"{owner} also builds in {other['name']}, which is missing from the module list")
        if relation["relationshipType"] == "CONTAINS" and other["name"] not in left_out:
            parts.append(other)

    for name in left_out:
        if name not in names:
            stop(f"{name} is left out, but JUCE no longer contains it")
    return parts


def folder_of(part, juce):
    where = re.search(r"Vendored at (\S+) in the JUCE", part.get("sourceInfo", ""))
    folder = juce / where.group(1) if where else None
    if folder is None or not folder.is_dir():
        stop(f"cannot find the folder of {part['name']}")
    return folder


def is_inside(file, folders):
    return any(folder in file.parents for folder in folders)


def licence_files(part, folder, other_parts):
    files = sorted(
        file
        for file in folder.rglob("*")
        if file.is_file()
        and LICENCE_FILE.search(file.name)
        and file.suffix.lower() not in SOURCE_SUFFIXES
        and not is_inside(file, other_parts)
    )
    if not files and (folder / "README").is_file():
        files = [folder / "README"]  # The JPEG library keeps its licence there.
    if not files:
        stop(f"{part['name']} has no licence file in {folder}")
    return files


def read(file):
    text = file.read_text(encoding="utf-8", errors="replace").replace("\r\n", "\n")
    if not text.strip():
        stop(f"{file} is empty")
    return text


def plain_text(comment):
    """The words of a comment without its slashes, stars and frames."""
    lines = []
    for line in comment.splitlines():
        line = re.sub(r"^\s*(/\*+|\*+/|//+|\*+|\"\s*//+)?", "", line)
        line = re.sub(r"(\*+/|\\n\"|\s\*+)\s*$", "", line).strip()
        lines.append("" if re.fullmatch(r"[-=*#/|\s]*", line) else line)
    return "\n".join(lines).strip()


def legal_paragraphs(text):
    """Long comments are mostly documentation, so only their legal paragraphs are kept."""
    if len(text) <= LONG_COMMENT:
        return text
    return "\n\n".join(p for p in re.split(r"\n\s*\n", text) if LEGAL.search(p))


def split_owners(text):
    """Separates the copyright lines from the notice below them, so files that differ only in those
    lines share one notice. A line that runs on into the next one is left alone, with the whole text."""
    lines = text.splitlines()
    owners = [line for line in lines if COPYRIGHT_LINE.match(line)]
    if not all(WHOLE_COPYRIGHT_LINE.search(line) for line in owners):
        return set(), text
    rest = "\n".join(line for line in lines if line not in owners).strip()
    return {re.sub(r"\s+", " ", line) for line in owners}, rest


def notices_in_sources(folder, other_parts):
    """Every different notice inside the source files, each with all the copyright lines above it."""
    owners_by_notice = defaultdict(set)
    for file in sorted(folder.rglob("*")):
        if file.suffix.lower() not in SOURCE_SUFFIXES or is_inside(file, other_parts):
            continue
        for comment in COMMENT.findall(file.read_text(encoding="utf-8", errors="replace")):
            text = legal_paragraphs(plain_text(comment))
            if not LEGAL.search(text):
                continue
            owners, rest = split_owners(text)
            owners_by_notice[re.sub(r"\n{3,}", "\n\n", rest)] |= owners

    return ["\n".join(sorted(owners) + ([""] if owners and rest else []) + ([rest] if rest else []))
            for rest, owners in owners_by_notice.items()]


def write_part(out, part, juce, folders):
    folder = folders[part["name"]]
    version = part.get("versionInfo", "")
    title = part["name"] if version == "NOASSERTION" else f"{part['name']} {version}"
    out.append("=" * 100)
    out.append(f"{title}\nLicence: {part['licenseDeclared']}\nFrom: {part.get('downloadLocation', '')}")
    if part["name"] in REQUIRED_SENTENCES:
        out.append(REQUIRED_SENTENCES[part["name"]])

    other_parts = [other for other in folders.values() if folder in other.parents]
    files = licence_files(part, folder, other_parts)
    for file in files:
        out.append(f"--- {file.relative_to(folder).as_posix()} " + "-" * 60)
        out.append(read(file).strip("\n"))

    notices = notices_in_sources(folder, other_parts)
    for name in set(LICENCE_FILE_NAMED_IN_NOTICE.findall("\n".join(notices))):
        if name.lower() not in {file.name.lower() for file in files}:
            stop(f"a notice in {part['name']} refers to {name}, which was not found")
    if notices:
        out.append(f"--- Notices inside the source files of {part['name']} " + "-" * 30)
        out.append(("\n\n" + "- " * 20 + "\n\n").join(notices))


def write_library(out, name, licence, address, folder):
    out.append("=" * 100)
    out.append(f"{name}\nLicence: {licence}\nFrom: {address}")
    out.append("--- LICENSE " + "-" * 60)
    out.append(read(Path(folder) / "LICENSE").strip("\n"))


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--app", required=True, help="The name of the app")
    parser.add_argument("--juce", type=Path, required=True)
    parser.add_argument("--modules", nargs="+", required=True)
    parser.add_argument("--left-out", nargs="*", default=[], help="Parts of these modules that we do not build")
    parser.add_argument("--library", nargs=4, action="append", default=[],
                        metavar=("NAME", "LICENCE", "ADDRESS", "FOLDER"), help="One that does not come with JUCE")
    parser.add_argument("--output", type=Path, required=True)
    options = parser.parse_args()

    spdx = json.loads(read(options.juce / "JUCE.spdx.json"))
    parts = find_parts(spdx, set(options.modules), set(options.left_out))
    if not parts:
        stop("JUCE's list names no bundled code at all, which cannot be right")
    folders = {part["name"]: folder_of(part, options.juce) for part in parts}
    juce_version = next(p["versionInfo"] for p in spdx["packages"] if p["name"] == "JUCE")

    out = [
        "THIRD-PARTY NOTICES",
        f"{options.app} contains code made by other people. Their licences and notices follow.",
        f"The app is built with JUCE {juce_version}, Copyright (c) Raw Material Software Limited, used under "
        "the JUCE 9 Starter licence.\nhttps://juce.com\n\nJUCE contains the parts below.",
        "\n".join(f"  - {part['name']} ({part['licenseDeclared']})" for part in parts),
        "The app also contains:",
        "\n".join(f"  - {name} ({licence})" for name, licence, _, _ in options.library),
    ]
    for library in options.library:
        write_library(out, *library)
    for part in parts:
        write_part(out, part, options.juce, folders)

    options.output.parent.mkdir(parents=True, exist_ok=True)
    text = "\n\n".join(out) + "\n"
    if not options.output.exists() or options.output.read_text(encoding="utf-8") != text:
        options.output.write_bytes(text.encode("utf-8"))


if __name__ == "__main__":
    main()
