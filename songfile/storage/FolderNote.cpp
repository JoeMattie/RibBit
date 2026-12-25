#include "songfile/storage/FolderNote.h"

#include "songfile/storage/FileNames.h"
#include "songfile/storage/NoteLines.h"

#include <utility>

namespace iconsequence {

namespace {

namespace fs = std::filesystem;

constexpr std::string_view noteName = "about-this-folder.txt";
constexpr std::string_view forPeople =
    "This file belongs to the songs in this folder. Leave it here. Without it, old songs may be brought here again.\n";
constexpr std::size_t longestNote = 64 * 1024 * 1024;

// What a line is about is its first name. No name may change once a release has written it.
constexpr std::string_view mark = "mark";
constexpr std::string_view savedIn = "savedIn";
constexpr std::string_view toBring = "toBring";
constexpr std::string_view brought = "brought";
constexpr std::string_view knownThrough = "knownThrough";
constexpr std::string_view finished = "finished";
constexpr std::string_view isOnlyOurs = "onlyOurs";
constexpr std::string_view file = "file";
constexpr std::string_view as = "as";
constexpr std::string_view content = "content";

using Line = std::vector<NoteValue>;

/// A name from a file must not lead out of the home folder.
bool staysInside(std::string_view name)
{
    if (name.empty())
        return true;
    if (name.find_first_of("\\:") != std::string_view::npos)
        return false;
    const std::string between = "/" + std::string(name) + "/";
    return between.find("//") == std::string::npos && between.find("/./") == std::string::npos &&
           between.find("/../") == std::string::npos;
}

bool isInSongsOrSounds(std::string_view folder)
{
    const std::string small = withSmallLetters(folder.substr(0, folder.find('/')));
    return small == withSmallLetters(songsInHome) || small == withSmallLetters(soundsInHome);
}

std::string valueOf(const Line& line, std::string_view name)
{
    for (const NoteValue& each : line)
        if (each.name == name)
            return each.value;
    return {};
}

std::set<Checksum> contentsOf(const Line& line)
{
    std::set<Checksum> contents;
    for (const NoteValue& each : line)
        if (const auto checksum = each.name == content ? Checksum::fromText(each.value) : std::nullopt)
            contents.insert(*checksum);
    return contents;
}

void begin(const Line& line, FolderNote& note)
{
    FolderNote::Unfinished next{
        {pathOf(line.front().value), !valueOf(line, isOnlyOurs).empty()}, valueOf(line, mark), {}, {}};
    if (note.unfinished && note.unfinished->from.folder == next.from.folder)
        next.newNames = std::move(note.unfinished->newNames);
    for (const NoteValue& each : line)
        if (each.name == file)
            next.files.insert(each.value);
    note.unfinished = std::move(next);
}

void addFolder(const std::string& folder, FolderNote& note)
{
    if (!isInSongsOrSounds(folder) && staysInside(folder))
        note.otherFolders.insert(folder);
}

void addBrought(const Line& line, FolderNote& note)
{
    const NewName name{line.front().value, valueOf(line, as)};
    addFolder(folderOfName(name.got), note);
    if (!note.unfinished)
        return;
    note.unfinished->files.erase(name.wanted);
    if (name.got != name.wanted)
        note.unfinished->newNames.push_back(name);
}

void apply(const Line& line, FolderNote& note)
{
    if (line.empty())
        return;
    const std::string& kind = line.front().name;
    if (kind == mark && note.mark.empty())
        note.mark = line.front().value;
    else if (kind == savedIn)
        addFolder(line.front().value, note);
    else if (kind == toBring)
        begin(line, note);
    else if (kind == brought)
        addBrought(line, note);
    else if (kind == knownThrough)
        note.knownThrough[pathOf(line.front().value)].merge(contentsOf(line));
    else if (kind == finished)
        note.unfinished.reset();
    if (kind == brought || kind == finished)
        note.known.merge(contentsOf(line));
}

std::string lineWithContents(std::string_view kind, const fs::path& home, const std::set<Checksum>& contents)
{
    NoteLine line;
    line.add(kind, textOf(home));
    for (const Checksum& each : contents)
        line.add(content, each.toText());
    return line.finish();
}

} // namespace

fs::path HomeOfSongs::at(std::string_view name) const
{
    return name.empty() ? folder : folder / pathOf(name);
}

std::string folderOfName(std::string_view name)
{
    const std::size_t end = name.rfind('/');
    return std::string(name.substr(0, end == std::string_view::npos ? 0 : end));
}

std::string savedInLine(std::string_view folder)
{
    return NoteLine().add(savedIn, folder).finish();
}

std::string toBringLine(const HomeOfSongs& from, std::string_view itsMark, const std::vector<std::string>& files)
{
    NoteLine line;
    line.add(toBring, textOf(from.folder)).add(mark, itsMark);
    if (from.isOnlyOurs)
        line.add(isOnlyOurs, "yes");
    for (const std::string& each : files)
        line.add(file, each);
    return line.finish();
}

std::string broughtLine(const NewName& name, const Checksum& checksum)
{
    return NoteLine().add(brought, name.wanted).add(as, name.got).add(content, checksum.toText()).finish();
}

std::string knownThroughLine(const fs::path& home, const std::set<Checksum>& contents)
{
    return lineWithContents(knownThrough, home, contents);
}

std::string finishedLine(const fs::path& from, const std::set<Checksum>& contents)
{
    return lineWithContents(finished, from, contents);
}

FolderNote folderNoteFromText(std::string_view text)
{
    FolderNote note;
    for (const Line& line : linesOfNote(text))
        apply(line, note);
    return note;
}

fs::path noteIn(const fs::path& home)
{
    return home / noteName;
}

DiskResult readFolderNote(Disk& disk, const fs::path& home, FolderNote& note)
{
    std::string text;
    const DiskResult result = disk.read(noteIn(home), longestNote, text);
    if (result == DiskResult::done)
        note = folderNoteFromText(text);
    const bool isNew = result == DiskResult::missing || disk.look(home) == Found::nothing;
    return isNew ? DiskResult::done : result;
}

DiskResult addToFolderNote(Disk& disk, const fs::path& home, std::string_view lines)
{
    const DiskResult added = disk.append(noteIn(home), lines);
    return added == DiskResult::missing ? writeNewFile(disk, noteIn(home), std::string(forPeople) + std::string(lines))
                                        : added;
}

std::string markOf(Disk& disk, const fs::path& home)
{
    FolderNote note;
    static_cast<void>(readFolderNote(disk, home, note));
    return note.mark;
}

std::string giveMark(Disk& disk, const fs::path& home)
{
    FolderNote note;
    if (readFolderNote(disk, home, note) != DiskResult::done || !note.mark.empty())
        return note.mark;
    static_cast<void>(addToFolderNote(disk, home, NoteLine().add(mark, randomLetters() + randomLetters()).finish()));
    return markOf(disk, home); // Another copy of the app may have been faster, and the first mark counts.
}

bool noteSavedIn(Disk& disk, const fs::path& home, const std::string& folder)
{
    FolderNote note;
    if (readFolderNote(disk, home, note) != DiskResult::done)
        return false;
    return isInSongsOrSounds(folder) || note.otherFolders.contains(folder) ||
           addToFolderNote(disk, home, savedInLine(folder)) == DiskResult::done;
}

} // namespace iconsequence
