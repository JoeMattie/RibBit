#include "songfile/storage/FolderNote.h"

#include "songfile/storage/FileNames.h"
#include "songfile/storage/NoteLines.h"

#include <algorithm>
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
constexpr std::string_view newMark = "newMark";
constexpr std::string_view insteadOf = "insteadOf";
constexpr std::string_view savedIn = "savedIn";
constexpr std::string_view toBring = "toBring";
constexpr std::string_view brought = "brought";
constexpr std::string_view known = "known";
constexpr std::string_view knownThrough = "knownThrough";
constexpr std::string_view finished = "finished";
constexpr std::string_view refused = "refused";
constexpr std::string_view refusedThrough = "refusedThrough";
constexpr std::string_view account = "account";
constexpr std::string_view isAgreed = "agreed";
constexpr std::string_view isOnlyOurs = "onlyOurs";
constexpr std::string_view file = "file";
constexpr std::string_view as = "as";
constexpr std::string_view content = "content";
constexpr std::string_view notReadable = "notReadable";

constexpr bool isOnWindows = static_cast<char>(fs::path::preferred_separator) == '\\';

using Line = std::vector<NoteValue>;

/// On Windows, both signs separate folders. On a Mac, "\" is part of a name like any other.
std::string withOurSeparators(std::string_view name)
{
    std::string ours(name);
    if constexpr (isOnWindows)
        std::ranges::replace(ours, '\\', '/');
    return ours;
}

/// A name from a file must not lead out of the home folder.
bool staysInside(std::string_view name)
{
    if (name.empty())
        return true;
    if constexpr (isOnWindows)
        if (name.find(':') != std::string_view::npos)
            return false;
    const std::string between = "/" + std::string(name) + "/";
    return between.find("//") == std::string::npos && between.find("/./") == std::string::npos &&
           between.find("/../") == std::string::npos;
}

std::string valueOf(const Line& line, std::string_view name)
{
    for (const NoteValue& each : line)
        if (each.name == name)
            return each.value;
    return {};
}

NotedFolder folderOf(const Line& line)
{
    return {line.front().value, valueOf(line, account)};
}

std::set<Checksum> contentsOf(const Line& line)
{
    std::set<Checksum> contents;
    for (const NoteValue& each : line)
        if (const auto checksum = each.name == content ? Checksum::fromText(each.value) : std::nullopt)
            contents.insert(*checksum);
    return contents;
}

std::set<std::string> valuesOf(const Line& line, std::string_view name)
{
    std::set<std::string> values;
    for (const NoteValue& each : line)
        if (each.name == name)
            values.insert(each.value);
    return values;
}

void begin(const Line& line, FolderNote& note)
{
    FolderNote::Unfinished next;
    next.from = folderOf(line);
    next.isOnlyOurs = !valueOf(line, isOnlyOurs).empty();
    next.mark = valueOf(line, mark);
    next.isAgreed = !valueOf(line, isAgreed).empty();
    next.contents = contentsOf(line);
    next.notReadable = valuesOf(line, notReadable);
    // The same list goes on, perhaps with another path of that folder.
    if (auto& last = note.unfinished;
        last && (last->from == next.from || (!next.mark.empty() && last->mark == next.mark))) {
        // Everything on that one is here, and this one is about something else.
        const bool isFinished = last->isAgreed && !next.isAgreed && last->mark == next.mark;
        if (!isFinished)
            next.names = std::move(last->names);
        if (!isFinished && last->isAgreed == next.isAgreed) // An answer is only about what is in its own line.
            next.contents.merge(last->contents);
    }
    auto newest = next.files.end();
    for (const NoteValue& each : line) {
        if (each.name == file)
            newest = next.files.insert_or_assign(each.value, Checksum{}).first;
        else if (each.name == content && newest != next.files.end())
            newest->second = Checksum::fromText(each.value).value_or(Checksum{});
    }
    note.unfinished = std::move(next);
}

void addFolder(std::string_view name, FolderNote& note)
{
    std::string folder = withOurSeparators(name);
    if (!isInPartOfHome(folder) && staysInside(folder))
        note.otherFolders.insert(std::move(folder));
}

void addBrought(const Line& line, FolderNote& note)
{
    const NewName name{line.front().value, valueOf(line, as)};
    addFolder(folderOfName(name.got), note);
    for (const Checksum& each : contentsOf(line))
        note.brought.push_back({note.unfinished ? note.unfinished->from : NotedFolder{}, name.wanted, name.got, each});
    if (!note.unfinished)
        return;
    note.unfinished->files.erase(name.wanted);
    auto& names = note.unfinished->names;
    if (std::ranges::find(names, name) == names.end())
        names.push_back(name);
}

void addKnownThrough(const Line& line, FolderNote& note)
{
    FolderNote::KnownThrough next{folderOf(line), valueOf(line, mark), contentsOf(line)};
    const auto isThis = [&](const auto& each) { return each.home == next.home && each.mark == next.mark; };
    const auto before = std::ranges::find_if(note.knownThrough, isThis);
    if (before == note.knownThrough.end())
        note.knownThrough.push_back(std::move(next));
    else
        before->contents.merge(next.contents);
}

FolderNote::Refused refusalIn(const Line& line)
{
    return {folderOf(line), valueOf(line, mark), contentsOf(line), valuesOf(line, notReadable)};
}

void apply(const Line& line, FolderNote& note)
{
    if (line.empty())
        return;
    const std::string& kind = line.front().name;
    if (kind == mark && note.mark.empty())
        note.mark = line.front().value;
    else if (kind == newMark && !note.mark.empty() && note.mark == valueOf(line, insteadOf))
        note.marksBefore.insert(std::exchange(note.mark, line.front().value));
    else if (kind == savedIn)
        addFolder(line.front().value, note);
    else if (kind == toBring)
        begin(line, note);
    else if (kind == brought)
        addBrought(line, note);
    else if (kind == knownThrough)
        addKnownThrough(line, note);
    else if (kind == refused)
        note.refused.push_back(refusalIn(line));
    else if (kind == refusedThrough)
        note.refusedThrough.push_back(refusalIn(line));
    if (kind == finished || kind == refused)
        note.unfinished.reset();
    if (kind == brought || kind == known)
        note.known.merge(contentsOf(line));
}

NoteLine lineAbout(const NotedFolder& folder, std::string_view kind)
{
    NoteLine line;
    line.add(kind, folder.name);
    if (!folder.account.empty())
        line.add(account, folder.account);
    return line;
}

std::string withContents(NoteLine line, const std::set<Checksum>& contents)
{
    for (const Checksum& each : contents)
        line.add(content, each.toText());
    return line.finish();
}

std::string withRefusal(NoteLine line, const FolderNote::Refused& all)
{
    line.add(mark, all.mark);
    for (const std::string& each : all.notReadable)
        line.add(notReadable, each);
    return withContents(std::move(line), all.contents);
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

bool isInPartOfHome(std::string_view name)
{
    const std::string small = withSmallLetters(name.substr(0, name.find('/')));
    return std::ranges::any_of(partsOfHome, [&](std::string_view part) { return small == withSmallLetters(part); });
}

std::string savedInLine(std::string_view folder)
{
    return NoteLine().add(savedIn, withOurSeparators(folder)).finish();
}

std::string toBringLine(const FolderNote::Unfinished& list)
{
    NoteLine line = lineAbout(list.from, toBring);
    line.add(mark, list.mark);
    if (list.isAgreed)
        line.add(isAgreed, "yes");
    if (list.isOnlyOurs)
        line.add(isOnlyOurs, "yes");
    for (const auto& [name, checksum] : list.files)
        line.add(file, name).add(content, checksum.toText());
    for (const std::string& each : list.notReadable)
        line.add(notReadable, each);
    return line.finish();
}

std::string broughtLine(const NewName& name, const Checksum& checksum)
{
    return NoteLine().add(brought, name.wanted).add(as, name.got).add(content, checksum.toText()).finish();
}

std::string knownLine(const NotedFolder& from, const std::set<Checksum>& contents)
{
    return withContents(lineAbout(from, known), contents);
}

std::string knownThroughLine(const FolderNote::KnownThrough& all)
{
    return withContents(lineAbout(all.home, knownThrough).add(mark, all.mark), all.contents);
}

std::string finishedLine(const NotedFolder& from)
{
    return lineAbout(from, finished).finish();
}

std::string refusedLine(const FolderNote::Refused& all)
{
    return withRefusal(lineAbout(all.home, refused), all);
}

std::string refusedThroughLine(const FolderNote::Refused& all)
{
    return withRefusal(lineAbout(all.home, refusedThrough), all);
}

void addLines(FolderNote& note, std::string_view lines)
{
    for (const Line& line : linesOfNote(lines))
        apply(line, note);
}

FolderNote folderNoteFromText(std::string_view text)
{
    FolderNote note;
    addLines(note, text);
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
    const bool isNew = result == DiskResult::missing || isDeleted(disk, home);
    return isNew ? DiskResult::done : result;
}

DiskResult addToFolderNote(Disk& disk, const fs::path& home, std::string_view lines)
{
    return addToNote(disk, noteIn(home), lines, forPeople);
}

std::string markOf(Disk& disk, const fs::path& home)
{
    FolderNote note;
    static_cast<void>(readFolderNote(disk, home, note));
    return note.mark;
}

HomeThen homeNow(Disk& disk, const fs::path& home, const fs::path& inside)
{
    return {home.empty() ? std::string() : markOf(disk, home),
            numberOfDriveAround(disk, disk.resolved(inside).parent_path())};
}

IsSame isStillIn(Disk& disk, const fs::path& home, const fs::path& inside, const HomeThen& then)
{
    FolderNote note;
    if (!home.empty() && readFolderNote(disk, home, note) != DiskResult::done)
        return IsSame::unknown;
    const std::string drive = homeNow(disk, home, inside).drive;
    if (drive == then.drive && (note.mark == then.mark || (then.mark.empty() && !drive.empty())))
        return IsSame::yes;
    const auto areTwo = [](const std::string& one, const std::string& other) {
        return !one.empty() && !other.empty() && one != other;
    };
    const bool hasNewMark = note.marksBefore.contains(then.mark);
    return areTwo(drive, then.drive) || (areTwo(note.mark, then.mark) && !hasNewMark) ? IsSame::no : IsSame::unknown;
}

std::string giveMark(Disk& disk, const fs::path& home)
{
    FolderNote note;
    if (readFolderNote(disk, home, note) != DiskResult::done || !note.mark.empty())
        return note.mark;
    static_cast<void>(addToFolderNote(disk, home, NoteLine().add(mark, randomLetters() + randomLetters()).finish()));
    return markOf(disk, home); // Another copy of the app may have been faster, and the first mark counts.
}

std::string giveNewMark(Disk& disk, const fs::path& home, std::string_view old)
{
    const std::string letters = randomLetters() + randomLetters();
    static_cast<void>(addToFolderNote(disk, home, NoteLine().add(newMark, letters).add(insteadOf, old).finish()));
    return markOf(disk, home); // Here, too, the first one counts.
}

bool noteSavedIn(Disk& disk, const fs::path& home, std::string_view name)
{
    const std::string folder = withOurSeparators(name);
    FolderNote note;
    if (readFolderNote(disk, home, note) != DiskResult::done)
        return false;
    return isInPartOfHome(folder) || note.otherFolders.contains(folder) ||
           addToFolderNote(disk, home, savedInLine(folder)) == DiskResult::done;
}

} // namespace iconsequence
