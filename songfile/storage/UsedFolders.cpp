#include "songfile/storage/UsedFolders.h"

#include "songfile/storage/NoteLines.h"
#include "songfile/storage/Places.h"

#include <algorithm>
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
};

std::string lineOf(const Entry& entry)
{
    NoteLine line;
    line.add("used", textOf(entry.home.folder)).add("mark", entry.mark);
    if (entry.home.isOnlyOurs)
        line.add("onlyOurs", "yes");
    return line.finish();
}

/// The oldest first, as they were written.
std::vector<Entry> entriesIn(std::string_view text)
{
    std::vector<Entry> entries;
    for (const auto& line : linesOfNote(text)) {
        Entry entry;
        for (const auto& [name, value] : line) {
            if (name == "used")
                entry.home.folder = pathOf(value);
            if (name == "mark")
                entry.mark = value;
            if (name == "onlyOurs")
                entry.home.isOnlyOurs = true;
        }
        if (!entry.home.folder.empty() && !entry.mark.empty())
            entries.push_back(std::move(entry));
    }
    return entries;
}

} // namespace

UsedFolders::UsedFolders(Disk& usedDisk, fs::path itsFile) : disk(usedDisk), file(std::move(itsFile)) {}

bool UsedFolders::savedIn(const HomeOfSongs& home, const fs::path& saved)
{
    const auto name = nameInHome(disk, home.folder, saved);
    if (!name)
        return true;
    const std::string mark = giveMark(disk, home.folder);
    return !mark.empty() && noteSavedIn(disk, home.folder, folderOfName(*name)) && addAtEnd(home, mark);
}

bool UsedFolders::isHere(const HomeOfSongs& home)
{
    const std::string mark = markOf(disk, home.folder);
    return !mark.empty() && addAtEnd(home, mark);
}

bool UsedFolders::addAtEnd(const HomeOfSongs& home, const std::string& mark)
{
    const Entry entry{home, mark};
    std::string text;
    const auto canRead = [&] { return disk.read(file, longestList, text) == DiskResult::done; };
    // When it is there after all, another copy of the app may have made it just now.
    if (!canRead() && disk.look(file) == Found::file && !canRead())
        return false;
    const auto entries = entriesIn(text);
    if (!entries.empty() && entries.back().mark == entry.mark && entries.back().home.folder == home.folder)
        return true;
    static_cast<void>(disk.makeFolder(file.parent_path())); // If that fails, writing fails too.
    return addToNote(disk, file, lineOf(entry)) == DiskResult::done;
}

std::vector<UsedFolder> UsedFolders::newestFirst()
{
    std::string text;
    static_cast<void>(disk.read(file, longestList, text));
    auto entries = entriesIn(text);
    std::ranges::reverse(entries);
    std::vector<UsedFolder> folders;
    std::set<std::pair<fs::path, std::string>> seen; // Two sticks can have had the same path.
    std::set<std::string> marks;
    for (Entry& entry : entries) {
        const bool isThere = markOf(disk, entry.home.folder) == entry.mark;
        // A folder that was moved has the same mark in its new place, and one that was copied has it in both.
        const bool wasMoved = !marks.insert(entry.mark).second && !isThere;
        if (seen.emplace(entry.home.folder, entry.mark).second && !wasMoved)
            folders.push_back({std::move(entry.home), std::move(entry.mark), isThere});
    }
    return folders;
}

} // namespace iconsequence
