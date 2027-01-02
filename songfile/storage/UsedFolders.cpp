#include "songfile/storage/UsedFolders.h"

#include "songfile/storage/NoteLines.h"
#include "songfile/storage/Places.h"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>

namespace iconsequence {

namespace {

namespace fs = std::filesystem;

constexpr std::size_t longestList = 16 * 1024 * 1024;

struct Entry {
    HomeOfSongs home;
    std::string mark;
    bool wasOnlyMoved = false;   ///< To this place, and nothing was saved.
    bool wasOnlyStarted = false; ///< For the first time, and nothing was saved.
    bool hasNo = false;          ///< Somebody did not want the songs from another folder there.
    std::string drive = {};      ///< Its number, see Disk.
    std::string placeOnDrive = {}; ///< Without the letter, which can be another one later.

    bool isUse() const { return !wasOnlyMoved && !wasOnlyStarted; }
};

std::string_view kindOf(const Entry& entry)
{
    return entry.wasOnlyMoved ? "movedTo" : entry.wasOnlyStarted ? "started" : "used";
}

std::string lineOf(const Entry& entry)
{
    NoteLine line;
    line.add(kindOf(entry), textOf(entry.home.folder)).add("mark", entry.mark);
    if (entry.home.isOnlyOurs)
        line.add("onlyOurs", "yes");
    if (entry.hasNo)
        line.add("saidNo", "yes");
    if (!entry.drive.empty())
        line.add("drive", entry.drive);
    if (!entry.placeOnDrive.empty())
        line.add("placeOnDrive", entry.placeOnDrive);
    return line.finish();
}

/// The oldest first, as they were written.
std::vector<Entry> entriesIn(std::string_view text)
{
    std::vector<Entry> entries;
    for (const auto& line : linesOfNote(text)) {
        Entry entry;
        for (const auto& [name, value] : line) {
            if (name == "used" || name == "movedTo" || name == "started")
                entry.home.folder = pathOf(value);
            entry.wasOnlyMoved = entry.wasOnlyMoved || name == "movedTo";
            entry.wasOnlyStarted = entry.wasOnlyStarted || name == "started";
            if (name == "mark")
                entry.mark = value;
            if (name == "onlyOurs")
                entry.home.isOnlyOurs = true;
            entry.hasNo = entry.hasNo || name == "saidNo";
            if (name == "drive")
                entry.drive = value;
            if (name == "placeOnDrive")
                entry.placeOnDrive = value;
        }
        if (!entry.home.folder.empty() && !entry.mark.empty())
            entries.push_back(std::move(entry));
    }
    return entries;
}

/// Nothing when it cannot be read just now.
std::optional<std::vector<Entry>> readAll(Disk& disk, const fs::path& file)
{
    std::string text;
    const auto canRead = [&] { return disk.readPatiently(file, longestList, text) == DiskResult::done; };
    // When it is there after all, another copy of the app may have made it just now.
    if (!canRead() && !isFileDeleted(disk, file) && !canRead())
        return std::nullopt;
    return entriesIn(text);
}

/// The top folder of the drive with this one, without links. Nothing when nobody can say.
std::optional<fs::path> topOfDrive(Disk& disk, const fs::path& folder)
{
    fs::path top = disk.resolved(folder);
    const std::string drive = disk.numberOfDrive(top);
    if (drive.empty())
        return std::nullopt;
    for (fs::path above = top.parent_path(); above != top; above = top.parent_path()) {
        const std::string next = disk.numberOfDrive(above);
        if (next.empty() && above.has_root_name()) // Nobody may look at it.
            return std::nullopt;
        if (next != drive)
            break;
        top = above;
    }
    return top;
}

std::string placeOnDrive(Disk& disk, const fs::path& folder)
{
    const auto top = topOfDrive(disk, folder);
    return top ? textOf(disk.resolved(folder).lexically_relative(*top)) : std::string();
}

bool add(Disk& disk, const fs::path& file, Entry entry)
{
    entry.drive = disk.numberOfDrive(entry.home.folder);
    entry.placeOnDrive = placeOnDrive(disk, entry.home.folder);
    static_cast<void>(disk.makeFolder(file.parent_path())); // If that fails, writing fails too.
    return addToNote(disk, file, lineOf(entry)) == DiskResult::done;
}

bool addAtEnd(Disk& disk, const fs::path& file, const Entry& entry)
{
    const auto entries = readAll(disk, file);
    if (!entries)
        return false;
    const auto isKnown = [&](const Entry& last) {
        return last.isUse() && last.mark == entry.mark && last.home.folder == entry.home.folder &&
               (last.hasNo || !entry.hasNo);
    };
    return (!entries->empty() && isKnown(entries->back())) || add(disk, file, entry);
}

bool isPlaceOf(Disk& disk, const fs::path& folder, const Entry& entry)
{
    const std::string drive = disk.numberOfDrive(folder);
    return entry.home.folder == folder && (drive.empty() || entry.drive.empty() || drive == entry.drive);
}

/// Where the folder of this entry would be now. If its drive has another letter, only a folder on the same drive can
/// show which one. Nothing while its drive is out, or when nobody knows the numbers.
std::optional<fs::path> placeNow(Disk& disk, const Entry& entry, const fs::path& onTheDrive)
{
    if (entry.drive.empty())
        return std::nullopt;
    if (numberOfDriveAround(disk, entry.home.folder) == entry.drive)
        return entry.home.folder;
    if (entry.placeOnDrive.empty() || disk.numberOfDrive(onTheDrive) != entry.drive)
        return std::nullopt;
    const auto top = topOfDrive(disk, onTheDrive);
    return top ? std::optional((*top / pathOf(entry.placeOnDrive)).lexically_normal()) : std::nullopt;
}

/// Whether a home folder is certainly not in this place any more, now that one with its mark is somewhere else.
bool hasLeft(Disk& disk, const Entry& entry, const fs::path& now)
{
    const fs::path before = placeNow(disk, entry, now).value_or(fs::path());
    if (before.empty()) // Two paths can lead to the same folder. Nothing else is certain without a number.
        return entry.drive.empty() && disk.isSameFile(entry.home.folder, now).value_or(false);
    FolderNote there;
    return isDeleted(disk, before) || disk.isSameFile(before, now).value_or(false) ||
           (disk.look(before) == Found::folder && readFolderNote(disk, before, there) == DiskResult::done &&
            there.mark != entry.mark);
}

/// Whether another folder with this mark is there, too. Only what is certain counts: two paths can also lead to one
/// folder.
bool isAlsoElsewhere(Disk& disk, const std::vector<Entry>& entries, const fs::path& home, const std::string& mark)
{
    const auto isAnotherAt = [&](const fs::path& place) {
        return place != home && markOf(disk, place) == mark && disk.isSameFile(place, home) == std::optional(false);
    };
    return std::ranges::any_of(entries, [&](const Entry& each) {
        return each.mark == mark &&
               (isAnotherAt(each.home.folder) || isAnotherAt(placeNow(disk, each, home).value_or(home)));
    });
}

} // namespace

UsedFolders::UsedFolders(Disk& usedDisk, fs::path itsFile) : disk(usedDisk), file(std::move(itsFile)) {}

bool UsedFolders::savedIn(const HomeOfSongs& home, const fs::path& saved)
{
    const auto name = nameInHome(disk, home.folder, saved);
    if (!name)
        return true;
    const std::string mark = ownMarkOf(home);
    return !mark.empty() && noteSavedIn(disk, home.folder, folderOfName(*name)) &&
           addAtEnd(disk, file, {.home = home, .mark = mark});
}

bool UsedFolders::savedInOther(const HomeOfSongs& home, const fs::path& saved)
{
    const auto name = nameInHome(disk, home.folder, saved);
    if (!name)
        return true;
    const std::string mark = isHere(home, true) ? giveMark(disk, home.folder) : std::string();
    const auto entries = readAll(disk, file);
    if (mark.empty() || !entries || !noteSavedIn(disk, home.folder, folderOfName(*name)))
        return false;
    return std::ranges::any_of(*entries, [&](const Entry& each) { return each.mark == mark; }) ||
           add(disk, file, {.home = home, .mark = mark, .wasOnlyMoved = true});
}

bool UsedFolders::isInUse(const HomeOfSongs& home)
{
    return addAtEndWithMark(home, false);
}

bool UsedFolders::saidNo(const HomeOfSongs& home)
{
    return addAtEndWithMark(home, true);
}

/// The home folder is made if nobody has done that yet.
bool UsedFolders::addAtEndWithMark(const HomeOfSongs& home, bool hasNo)
{
    static_cast<void>(disk.makeFolder(home.folder)); // If that fails, giving it a mark fails too.
    const std::string mark = ownMarkOf(home);
    return !mark.empty() && addAtEnd(disk, file, {.home = home, .mark = mark, .hasNo = hasNo});
}

/// Not the one of a folder that somebody has copied. Empty when it did not work.
std::string UsedFolders::ownMarkOf(const HomeOfSongs& home)
{
    return isHere(home) ? giveMark(disk, home.folder) : std::string();
}

bool UsedFolders::hasNo()
{
    const auto entries = readAll(disk, file);
    return !entries || std::ranges::any_of(*entries, &Entry::hasNo);
}

bool UsedFolders::isHere(const HomeOfSongs& home, bool isOfAnotherCopy)
{
    FolderNote note; // Without it, a copied folder would keep the mark of the first one.
    const auto entries = readAll(disk, file);
    if (!entries || readFolderNote(disk, home.folder, note) != DiskResult::done)
        return false;
    std::string mark = note.mark;
    const auto isIt = [&](const Entry& each) { return each.mark == mark; };
    const auto last = std::find_if(entries->rbegin(), entries->rend(), isIt);
    const bool isKnown = last != entries->rend();
    const bool isMoved = isKnown && !isPlaceOf(disk, home.folder, *last);
    if (isAlsoElsewhere(disk, *entries, home.folder, mark) || (isMoved && !hasLeft(disk, *last, home.folder))) {
        const std::string old = std::exchange(mark, giveNewMark(disk, home.folder, mark));
        if (mark == old || mark.empty())
            return false;
    } else if (isKnown) {
        // Nobody could read the number of its drive then. Without one, the app never knows that the folder is gone.
        const bool hasNumberNow = last->drive.empty() && !disk.numberOfDrive(home.folder).empty();
        return (!isMoved && !hasNumberNow) || add(disk, file, {.home = home, .mark = mark, .wasOnlyMoved = true});
    }
    const auto hasNothing = [&](std::string_view part) {
        return isMissingOrEmpty(disk, home.at(part), part == songsInHome ? home.isShippedTemplate : nullptr);
    };
    if (home.isOnlyOurs || std::ranges::all_of(partsOfHome, hasNothing))
        return true;
    mark = giveMark(disk, home.folder);
    return !mark.empty() && add(disk, file,
                                {.home = home,
                                 .mark = mark,
                                 .wasOnlyMoved = isOfAnotherCopy, // Without any other line, that is the lowest turn.
                                 .wasOnlyStarted = !isOfAnotherCopy});
}

bool UsedFolders::isOnlyHere(const fs::path& home)
{
    const auto entries = readAll(disk, file);
    const std::string mark = markOf(disk, home);
    if (!entries || mark.empty())
        return false;
    const auto isIt = [&](const Entry& each) { return each.mark == mark; };
    const auto last = std::find_if(entries->rbegin(), entries->rend(), isIt);
    const auto isElsewhere = [&](const Entry& each) {
        return isIt(each) && !isPlaceOf(disk, home, each) && !hasLeft(disk, each, home);
    };
    return last != entries->rend() && isPlaceOf(disk, home, *last) && std::ranges::none_of(*entries, isElsewhere);
}

bool UsedFolders::isAlwaysOnThisDrive(const HomeOfSongs& home, const std::string& mark)
{
    const auto entries = readAll(disk, file);
    const std::string drive = disk.numberOfDrive(home.folder);
    const auto isThisPlace = [&](const Entry& each) { return each.mark == mark && each.home.folder == home.folder; };
    return entries && !drive.empty() && std::ranges::any_of(*entries, isThisPlace) &&
           std::ranges::all_of(*entries, [&](const Entry& each) { return !isThisPlace(each) || each.drive == drive; });
}

DiskResult UsedFolders::look()
{
    return lookAtNote(disk, file);
}

std::optional<std::vector<UsedFolder>> UsedFolders::newestFirst(const fs::path& runsIn)
{
    const auto all = readAll(disk, file);
    if (!all)
        return std::nullopt;
    const std::vector<Entry>& entries = *all;
    std::map<std::string, std::size_t> lastUse; // By mark. A folder that was only moved keeps its place in the row.
    std::set<std::string> inUse;
    std::vector<std::pair<std::size_t, std::size_t>> row;
    for (std::size_t at = 0; at < entries.size(); ++at) {
        std::size_t& last = lastUse[entries[at].mark];
        last = entries[at].wasOnlyMoved ? last : at;
        row.emplace_back(last, at);
        if (entries[at].isUse())
            inUse.insert(entries[at].mark);
    }
    std::ranges::sort(row, std::greater{});

    std::vector<UsedFolder> folders;
    std::set<std::string> marksThatAreThere;
    std::set<std::pair<fs::path, std::string>> seen; // Two sticks can have had the same path.
    for (const auto& [use, at] : row) {
        HomeOfSongs home = entries[at].home;
        const std::string& mark = entries[at].mark;
        bool isThere = markOf(disk, home.folder) == mark;
        if (!isThere && !runsIn.empty()) {
            const auto now = placeNow(disk, entries[at], runsIn);
            isThere = now && markOf(disk, *now) == mark; // Only the mark says that it is the same one.
            home.folder = isThere ? *now : home.folder;
        }
        if (!seen.emplace(home.folder, mark).second)
            continue;
        folders.push_back({.home = home,
                           .mark = mark,
                           .isThere = isThere,
                           .turn = use + 1,
                           .wasOnlyStarted = !inUse.contains(mark),
                           .drive = entries[at].drive});
        if (folders.back().isThere)
            marksThatAreThere.insert(mark);
    }
    // A folder that was moved has the same mark in its new place, and one that was copied has it in both.
    std::set<std::string> marks;
    std::erase_if(folders, [&](const UsedFolder& each) {
        return !each.isThere && (marksThatAreThere.contains(each.mark) || !marks.insert(each.mark).second);
    });
    return folders;
}

} // namespace iconsequence
