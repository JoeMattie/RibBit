#include "HomeFolder.h"
#include "AppFolders.h"
#include "Paths.h"

#include <algorithm>
#include <array>

namespace iconsequence {

namespace {
namespace fs = std::filesystem;

constexpr std::array licences{"LICENSE.txt", "NOTICE.txt", "THIRD-PARTY-NOTICES.txt"};

std::array<fs::path, 3> theirFoldersIn(const fs::path& home)
{
    const auto folders = AppFolders::in(home);
    return {pathTo(folders.songs), pathTo(folders.exports), pathTo(folders.sounds)};
}

// By the files themselves, because short names, links and other drive letters can hide where a folder is.
bool isInside(Disk& disk, const fs::path& folder, const fs::path& around)
{
    for (auto at = disk.resolved(folder); !at.empty(); at = at.parent_path()) {
        if (disk.isSameFile(at, around).value_or(false))
            return true;
        if (at == at.parent_path())
            break;
    }
    return false;
}

// Somebody may have deleted the licences later. Then the person's own folders are there.
bool hasItsFiles(Disk& disk, const fs::path& app)
{
    return std::ranges::any_of(licences, [&](const char* name) { return disk.look(app / name) == Found::file; }) ||
           std::ranges::any_of(theirFoldersIn(app),
                               [&](const fs::path& theirs) { return disk.look(theirs) == Found::folder; });
}

// For a name with 100 letters, the most that fileNameFor() makes. Saving can do longer paths, but not every window of
// the system can.
bool hasRoomForNames(const fs::path& home)
{
    constexpr std::size_t longestPath = 259;
    constexpr std::size_t longestSong =
        std::string_view{"/Exports/"}.size() + 100 + std::string_view{" 9999.rib"}.size();
    return home.native().size() + longestSong <= longestPath;
}

// Only an attempt shows what rights, a switch on the stick or a protection of folders allow.
bool canWriteIn(Disk& disk, const fs::path& folder)
{
    std::unique_ptr<NewFile> file;
    const auto made = disk.makeFile(folder / pathOf(("try-" + juce::Uuid{}.toString() + ".tmp").toStdString()), file);
    if (file != nullptr)
        file->discard();
    return made == DiskResult::done || made == DiskResult::full; // Saving tells the person when a drive is full.
}

bool canHoldSongs(Disk& disk, const fs::path& home)
{
    return std::ranges::all_of(theirFoldersIn(home), [&](const fs::path& theirs) {
        return canWriteIn(disk, disk.look(theirs) == Found::nothing ? home : theirs);
    });
}

std::optional<WhyDocuments> whyNotBesideApp(Disk& disk, const PlaceOfApp& place)
{
    if (!place.isOnWindows)
        return WhyDocuments::notOnWindows;
    if (isInside(disk, place.app, place.temporary))
        return WhyDocuments::insideZip;
    if (!hasItsFiles(disk, place.app))
        return WhyDocuments::withoutItsFiles;
    if (!hasRoomForNames(place.app))
        return WhyDocuments::pathTooLong;
    if (!canHoldSongs(disk, place.app))
        return WhyDocuments::cannotWrite;
    return std::nullopt;
}
} // namespace

HomeFolder homeFolderFor(Disk& disk, const PlaceOfApp& place)
{
    const auto why = whyNotBesideApp(disk, place);
    return {.folder = why ? place.documents : place.app, .whyDocuments = why};
}

fs::path HomeFolder::inDocuments()
{
    // Asks the system each time, because a person can move their Documents folder.
    const auto documents = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
    return pathTo(documents.getChildFile(ICONSEQUENCE_PRODUCT_NAME));
}

HomeFolder HomeFolder::ofThisApp()
{
    const auto isOnWindows = (juce::SystemStats::getOperatingSystemType() & juce::SystemStats::Windows) != 0;
    const auto program = juce::File::getSpecialLocation(juce::File::currentExecutableFile);
    const auto temporary = juce::File::getSpecialLocation(juce::File::tempDirectory);
    return homeFolderFor(realDisk(), {.isOnWindows = isOnWindows,
                                      .app = pathTo(program.getParentDirectory()),
                                      .temporary = pathTo(temporary),
                                      .documents = inDocuments()});
}

} // namespace iconsequence
