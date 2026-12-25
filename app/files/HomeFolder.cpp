#include "HomeFolder.h"
#include "AppFolders.h"
#include "Paths.h"
#include "songfile/storage/FileNames.h"

#include <algorithm>
#include <array>

namespace iconsequence {

namespace {
namespace fs = std::filesystem;

constexpr std::array licences{"LICENSE.txt", "NOTICE.txt", "THIRD-PARTY-NOTICES.txt"};

// By the folders themselves, because short names, links and other drive letters can hide where one is. Nothing when
// the system does not tell which folder `around` is. When it does, no folder that it cannot tell is that one.
std::optional<bool> isInside(Disk& disk, const fs::path& folder, const fs::path& around)
{
    if (around.empty())
        return std::nullopt;
    if (disk.look(around) == Found::nothing)
        return false;
    for (auto at = disk.resolved(folder); !at.empty(); at = at.parent_path()) {
        if (disk.isSameFile(at, around).value_or(false))
            return true;
        if (at == at.parent_path())
            break;
    }
    // With another name for the same folder, because nobody asks the system about two equal ones.
    return disk.isSameFile(around, around / ".") ? std::optional{false} : std::nullopt;
}

bool isNoFolder(Disk& disk, const fs::path& folder)
{
    const auto found = disk.look(folder);
    return found == Found::nothing || found == Found::file;
}

// Also when the folder does not let anybody look.
bool mayHold(Disk& disk, const fs::path& folder, const FileKind& kind)
{
    std::vector<FileInFolder> files;
    return !isNoFolder(disk, folder) &&
           (disk.list(folder, files) != DiskResult::done ||
            std::ranges::any_of(files, [&](const FileInFolder& file) { return isNamedLike(kind, file.name); }));
}

bool mayHoldInside(Disk& disk, const fs::path& folder, const FileKind& kind)
{
    std::vector<std::string> inside;
    const auto holdsOne = [&](const std::string& name) { return mayHold(disk, folder / pathOf(name), kind); };
    return !isNoFolder(disk, folder) &&
           (mayHold(disk, folder, kind) || disk.listFolders(folder, inside) != DiskResult::done ||
            std::ranges::any_of(inside, holdsOne));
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

// Always the same few names, so that a later start knows what a crash has left behind.
std::vector<fs::path> triesIn(const fs::path& folder)
{
    std::vector<fs::path> tries;
    for (const auto* number : {"", " 2", " 3", " 4", " 5"})
        tries.push_back(folder / pathOf(std::string{ICONSEQUENCE_PRODUCT_NAME " write test"} + number + ".tmp"));
    return tries;
}

// Only an attempt shows what rights, a switch on the stick or a protection of folders allow.
bool canWriteIn(Disk& disk, const fs::path& folder)
{
    std::unique_ptr<NewFile> file;
    auto made = DiskResult::taken;
    for (const auto& attempt : triesIn(folder))
        if (made == DiskResult::taken) // By a person, a crash or another copy of the app that is starting, too.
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
bool canHoldSongsSoon(Disk& disk, const fs::path& home, const Clock& clock)
{
    const auto end = clock.now() + std::chrono::seconds{1};
    while (!canHoldSongs(disk, home)) {
        if (clock.now() >= end)
            return false;
        clock.wait(std::chrono::milliseconds{250});
    }
    return true;
}
} // namespace

HomeFolder homeFolderFor(Disk& disk, const PlaceOfApp& place, const Clock& clock)
{
    const auto inDocuments = [&](WhyDocuments why) {
        return HomeFolder{.folder = place.documents, .whyDocuments = why};
    };
    if (!place.isOnWindows)
        return inDocuments(WhyDocuments::notOnWindows);
    const auto isInsideZip = isInside(disk, place.app, place.temporary);
    const auto isNewCopy = !mayHoldSongsOrSounds(disk, place.app);
    if (isInsideZip == true) {
        auto home = inDocuments(WhyDocuments::insideZip);
        home.leavesSongs = !isNewCopy;
        return home;
    }

    // Songs that are there count more than all that follows, or they would seem to be gone.
    if (isNewCopy) {
        const auto holdsTheApp = [&](const fs::path& folder) { return isInside(disk, place.app, folder) == true; };
        if (!isInsideZip)
            return inDocuments(WhyDocuments::maybeInsideZip);
        if (!hasAllLicences(disk, place.app))
            return inDocuments(WhyDocuments::withoutItsFiles);
        if (std::ranges::any_of(place.programs, holdsTheApp))
            return inDocuments(WhyDocuments::amongPrograms);
        if (!hasRoomForNames(disk, place.app))
            return inDocuments(WhyDocuments::pathTooLong);
        if (place.rights == Rights::raised)
            return inDocuments(WhyDocuments::asAdministrator);
    }
    const auto canWrite = canHoldSongsSoon(disk, place.app, clock);
    if (isNewCopy && !canWrite)
        return inDocuments(WhyDocuments::cannotWrite);
    return {.folder = place.app, .whyDocuments = {}, .canWrite = canWrite};
}

void removeLeftTries(Disk& disk, const PlaceOfApp& place)
{
    const auto folders = AppFolders::in(place.app);
    for (const auto& each : {place.app, pathTo(folders.songs), pathTo(folders.exports), pathTo(folders.sounds)})
        for (const auto& attempt : triesIn(each))
            static_cast<void>(disk.removeOurs(attempt, checksumOf({}))); // The next start tries again.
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
    PlaceOfApp place{.documents = HomeFolder::inDocuments()};
#if JUCE_WINDOWS // A Mac would make an empty folder for temporary files.
    const auto program = juce::File::getSpecialLocation(juce::File::currentExecutableFile);
    place.isOnWindows = true;
    place.app = pathTo(program.getParentDirectory());
    place.temporary = pathTo(juce::File::getSpecialLocation(juce::File::tempDirectory));
    place.programs = {pathTo(juce::File::getSpecialLocation(juce::File::globalApplicationsDirectory)),
                      pathTo(juce::File::getSpecialLocation(juce::File::globalApplicationsDirectoryX86))};
    place.rights = rightsOfThisApp();
#endif
    return place;
}

} // namespace iconsequence
