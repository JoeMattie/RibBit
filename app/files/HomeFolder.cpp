#include "HomeFolder.h"
#include "AppFolders.h"
#include "Paths.h"
#include "songfile/storage/FileNames.h"

#include <algorithm>
#include <array>
#include <thread>

namespace iconsequence {

namespace {
namespace fs = std::filesystem;
using Wait = std::function<void(std::chrono::milliseconds)>;

constexpr std::array licences{"LICENSE.txt", "NOTICE.txt", "THIRD-PARTY-NOTICES.txt"};

// By the folders themselves, because short names, links and other drive letters can hide where one is. Nothing when
// the system does not tell which folder `around` is. When it does, no folder that it cannot tell is that one.
std::optional<bool> isInside(Disk& disk, const fs::path& folder, const fs::path& around)
{
    if (disk.look(around) == Found::nothing)
        return false;
    for (auto at = disk.resolved(folder); !at.empty(); at = at.parent_path()) {
        if (disk.isSameFile(at, around).value_or(false))
            return true;
        if (at == at.parent_path())
            break;
    }
    return disk.isSameFile(around, around.parent_path()) ? std::optional{false} : std::nullopt;
}

// Also when the folder does not let anybody look.
bool mayHold(Disk& disk, const fs::path& folder, const FileKind& kind)
{
    const auto found = disk.look(folder);
    if (found == Found::nothing || found == Found::file)
        return false;
    std::vector<FileInFolder> files;
    return disk.list(folder, files) != DiskResult::done ||
           std::ranges::any_of(files, [&](const FileInFolder& file) { return isNamedLike(kind, file.name); });
}

bool mayHoldInside(Disk& disk, const fs::path& folder, const FileKind& kind)
{
    std::vector<std::string> inside;
    if (mayHold(disk, folder, kind))
        return true;
    static_cast<void>(disk.listFolders(folder, inside));
    return std::ranges::any_of(inside,
                               [&](const std::string& name) { return mayHold(disk, folder / pathOf(name), kind); });
}

bool mayHoldSongsOrSounds(Disk& disk, const fs::path& home)
{
    const auto folders = AppFolders::in(home);
    return mayHoldInside(disk, pathTo(folders.songs), songFile) ||
           mayHoldInside(disk, pathTo(folders.sounds), soundFile);
}

bool hasAllLicences(Disk& disk, const fs::path& app)
{
    return std::ranges::all_of(licences, [&](const char* name) { return disk.look(app / name) == Found::file; });
}

// For a name with 100 letters, the most that fileNameFor() makes. An emoji counts as two, and a folder inside Songs
// needs room as well. RibBit can save and open longer paths, but not every window of the system and every other
// program can. With room for 100 emoji, most folders on a desktop would be too long already.
bool hasRoomForNames(Disk& disk, const fs::path& home)
{
    constexpr std::size_t longestPath = 259;
    constexpr std::size_t longestSong =
        std::string_view{"/Exports/"}.size() + 100 + std::string_view{" 9999.rib"}.size();
    // The app can be started by another name of the folder, such as one with a letter for a folder deep inside.
    const auto letters = std::max(home.native().size(), disk.resolved(home).native().size());
    return letters + longestSong <= longestPath;
}

// Only an attempt shows what rights, a switch on the stick or a protection of folders allow.
bool canWriteIn(Disk& disk, const fs::path& folder)
{
    // Always the same name, so that the next start can remove what a crash leaves behind.
    const auto attempt = folder / pathOf(ICONSEQUENCE_PRODUCT_NAME " write test.tmp");
    std::unique_ptr<NewFile> file;
    auto made = disk.makeFile(attempt, file);
    if (made == DiskResult::taken && isGone(disk.removeOurs(attempt, checksumOf({}))))
        made = disk.makeFile(attempt, file);
    if (file != nullptr)
        file->discard();
    return made == DiskResult::done || made == DiskResult::full; // Saving tells the person when a drive is full.
}

bool canHoldSongs(Disk& disk, const fs::path& home)
{
    const auto folders = AppFolders::in(home);
    return std::ranges::all_of(std::array{folders.songs, folders.exports, folders.sounds}, [&](const juce::File& each) {
        const auto theirs = pathTo(each);
        return canWriteIn(disk, disk.look(theirs) == Found::nothing ? home : theirs);
    });
}

// A virus scanner, a program that syncs or a slow stick can hold a folder for a moment.
bool canHoldSongsSoon(Disk& disk, const fs::path& home, const Wait& wait)
{
    constexpr int mostTries = 5;
    constexpr std::chrono::milliseconds betweenTries{250};
    for (int tries = 1; !canHoldSongs(disk, home); ++tries) {
        if (tries == mostTries)
            return false;
        wait(betweenTries);
    }
    return true;
}
} // namespace

HomeFolder homeFolderFor(Disk& disk, const PlaceOfApp& place, const Wait& wait)
{
    const auto inDocuments = [&](WhyDocuments why) {
        return HomeFolder{.folder = place.documents, .whyDocuments = why};
    };
    if (!place.isOnWindows)
        return inDocuments(WhyDocuments::notOnWindows);
    const auto isInsideZip = isInside(disk, place.app, place.temporary);
    if (isInsideZip == true)
        return inDocuments(WhyDocuments::insideZip);

    // Songs that are there count more than all that follows, or they would seem to be gone.
    const auto isNewCopy = !mayHoldSongsOrSounds(disk, place.app);
    if (isNewCopy) {
        if (!isInsideZip)
            return inDocuments(WhyDocuments::maybeInsideZip);
        if (!hasAllLicences(disk, place.app))
            return inDocuments(WhyDocuments::withoutItsFiles);
        if (!hasRoomForNames(disk, place.app))
            return inDocuments(WhyDocuments::pathTooLong);
    }
    const Wait sleep = [](std::chrono::milliseconds time) { std::this_thread::sleep_for(time); };
    const auto canWrite = canHoldSongsSoon(disk, place.app, wait ? wait : sleep);
    if (isNewCopy && !canWrite)
        return inDocuments(WhyDocuments::cannotWrite);
    return {.folder = place.app, .whyDocuments = {}, .canWrite = canWrite};
}

fs::path HomeFolder::inDocuments()
{
    // Asks the system each time, because a person can move their Documents folder.
    const auto documents = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
    return pathTo(documents.getChildFile(ICONSEQUENCE_PRODUCT_NAME));
}

HomeFolder HomeFolder::ofThisApp()
{
    return homeFolderFor(realDisk(), PlaceOfApp::ofThisApp());
}

PlaceOfApp PlaceOfApp::ofThisApp()
{
    const auto isOnWindows = (juce::SystemStats::getOperatingSystemType() & juce::SystemStats::Windows) != 0;
    const auto program = juce::File::getSpecialLocation(juce::File::currentExecutableFile);
    const auto temporary = juce::File::getSpecialLocation(juce::File::tempDirectory);
    return {.isOnWindows = isOnWindows,
            .app = pathTo(program.getParentDirectory()),
            .temporary = pathTo(temporary),
            .documents = HomeFolder::inDocuments()};
}

} // namespace iconsequence
