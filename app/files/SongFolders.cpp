#include "SongFolders.h"
#include "LastFolders.h"
#include "Paths.h"
#include "songfile/format/FileKind.h"
#include "songfile/storage/FileNames.h"
#include "songfile/storage/NoteLines.h"
#include "songfile/storage/Places.h"

namespace iconsequence {

namespace {
// UsedFolders leaves out lines that begin like this.
constexpr std::string_view songsIn = "songsIn";
constexpr std::string_view fromHome = "fromHome";
constexpr std::string_view onlyFor = "onlyFor";

struct NotedSongs {
    std::string folder;
    bool isFromHome = false; // Else it is a whole path.
    std::string onlyForHome; // Of the copy of the app that used it. Empty when it counts for all of them.

    bool operator==(const NotedSongs&) const = default;
};

std::string lineOf(const NotedSongs& entry)
{
    NoteLine line;
    line.add(songsIn, entry.folder);
    if (entry.isFromHome)
        line.add(fromHome, "yes");
    if (!entry.onlyForHome.empty())
        line.add(onlyFor, entry.onlyForHome);
    return line.finish();
}

// The oldest first. Nothing when the file cannot be read just now.
std::optional<std::vector<NotedSongs>> readNoted(Disk& disk, const std::filesystem::path& file)
{
    constexpr std::size_t longestList = 16 * 1024 * 1024;
    std::string text;
    const auto canRead = [&] { return disk.readPatiently(file, longestList, text) == DiskResult::done; };
    // When it is there after all, another copy of the app may have made it just now.
    if (!canRead() && !isFileDeleted(disk, file) && !canRead())
        return std::nullopt;
    std::vector<NotedSongs> entries;
    for (const auto& line : linesOfNote(text)) {
        if (line.empty() || line.front().name != songsIn)
            continue;
        NotedSongs entry{.folder = line.front().value, .isFromHome = false, .onlyForHome = {}};
        for (const auto& [name, value] : line) {
            entry.isFromHome = entry.isFromHome || name == fromHome;
            if (name == onlyFor)
                entry.onlyForHome = value;
        }
        entries.push_back(std::move(entry));
    }
    return entries;
}

// Those of this copy of the app. If the first one takes no files, new songs go into the one in Documents.
std::vector<HomeOfSongs> homesOf(const AppFolders& folders)
{
    std::vector<HomeOfSongs> homes;
    if (folders.home != juce::File{})
        homes.push_back({pathTo(folders.home)});
    if (folders.home != juce::File{} && !folders.homeTakesFiles)
        homes.push_back({pathTo(folders.homeInDocuments)});
    return homes;
}

// Nothing for a Songs folder, because that is in the list anyway.
std::optional<NotedSongs> entryFor(Disk& disk, const AppFolders& folders, const std::filesystem::path& folder)
{
    for (const auto& songs : songsFolders(folders))
        if (isOneFolder(disk, folder, songs))
            return std::nullopt;
    for (const auto& home : homesOf(folders))
        if (auto name = nameInHome(disk, home.folder, folder))
            return NotedSongs{.folder = std::move(*name), .isFromHome = true, .onlyForHome = {}};
    const auto isInOtherHome = folders.home != juce::File{} &&
                               homeAround(fileOf(disk.resolved(folder)), folders.homeInDocuments) != juce::File{};
    return NotedSongs{.folder = textOf(folder),
                      .isFromHome = false,
                      .onlyForHome = isInOtherHome ? textOf(pathTo(folders.home)) : std::string{}};
}

bool noteFolder(Disk& disk, const AppFolders& folders, const std::filesystem::path& folder)
{
    const auto entry = entryFor(disk, folders, folder);
    if (!entry)
        return true;
    const auto file = pathTo(folders.usedHomes);
    const auto before = readNoted(disk, file);
    if (!before)
        return false;
    if (!before->empty() && before->back() == *entry)
        return true;
    static_cast<void>(disk.makeFolder(file.parent_path())); // If that fails, writing fails too.
    return addToNote(disk, file, lineOf(*entry)) == DiskResult::done;
}

void addOnce(std::vector<std::filesystem::path>& all, const std::filesystem::path& folder)
{
    if (all.size() < SongFolders::most && std::ranges::find(all, folder) == all.end())
        all.push_back(folder);
}

std::vector<std::filesystem::path> foldersFor(const AppFolders& folders, const std::vector<NotedSongs>& entries)
{
    std::vector<std::filesystem::path> found;
    const auto home = textOf(pathTo(folders.home));
    for (auto entry = entries.rbegin(); entry != entries.rend(); ++entry) {
        if (entry->isFromHome)
            for (const auto& each : homesOf(folders))
                addOnce(found, each.at(entry->folder));
        else if (entry->onlyForHome.empty() || entry->onlyForHome == home)
            addOnce(found, pathOf(entry->folder));
    }
    return found;
}

// Where songs were saved on another computer, if the home folder is on a stick, and where they came to when they were
// brought over.
std::vector<std::filesystem::path> foldersNotedBesideSongs(Disk& disk, const AppFolders& folders)
{
    std::vector<std::filesystem::path> found;
    for (const auto& home : homesOf(folders)) {
        FolderNote note;
        static_cast<void>(readFolderNote(disk, home.folder, note)); // If that fails, the next look finds them.
        for (const auto& folder : note.otherFolders)
            addOnce(found, home.at(folder));
        for (const auto& brought : note.brought)
            if (const auto folder = folderOfName(brought.name);
                folder != songsInHome && isNamedLike(songFile, textOf(home.at(brought.name).filename())))
                addOnce(found, home.at(folder));
    }
    return found;
}
} // namespace

SongFolders::SongFolders(Disk& usedDisk, const AppFolders& appFolders) : disk(usedDisk), folders(appFolders) {}

void SongFolders::used(const juce::File& song)
{
    const auto folder = pathTo(song.getParentDirectory());
    if (folder == pathTo(folders.songs))
        return;
    for (auto* list : {&usedNow, &notNoted})
        std::erase(*list, folder);
    usedNow.insert(usedNow.begin(), folder);
    notNoted.push_back(folder);
    putTogether();
    noteThem();
}

void SongFolders::noteThem()
{
    if (!mayUseList() || notNoted.empty())
        return;
    background.run(
        [&usedDisk = disk, places = folders, these = std::exchange(notNoted, {})] {
            Paths failed;
            for (const auto& folder : these)
                if (!noteFolder(usedDisk, places, folder))
                    failed.push_back(folder);
            return failed;
        },
        [this](Paths failed) {
            for (const auto& folder : notNoted) // They were used later.
                std::erase(failed, folder);
            notNoted.insert(notNoted.begin(), failed.begin(), failed.end());
        });
}

void SongFolders::lookAgain()
{
    if (folders.usedHomes == juce::File{})
        return;
    mustLookAgain = isLooking;
    if (std::exchange(isLooking, true)) // A slow drive must not collect a queue of these.
        return;
    noteThem();
    if (mayUseList())
        background.run([&usedDisk = disk, file = pathTo(folders.usedHomes)] { return readNoted(usedDisk, file); },
                       [this](const std::optional<std::vector<NotedSongs>>& entries) {
                           if (entries)
                               noted = foldersFor(folders, *entries);
                           putTogether();
                       });
    // Apart, because the drive with the home folder can be a slow one.
    background.run([&usedDisk = disk, places = folders] { return foldersNotedBesideSongs(usedDisk, places); },
                   [this](Paths found) {
                       besideSongs = std::move(found);
                       putTogether();
                       isLooking = false;
                       if (std::exchange(mustLookAgain, false))
                           lookAgain();
                   });
}

void SongFolders::putTogether()
{
    Paths together;
    for (const auto* list : {&usedNow, &noted, &besideSongs})
        for (const auto& folder : *list)
            addOnce(together, folder);
    if (std::exchange(all, together) != together)
        changed();
}

} // namespace iconsequence
