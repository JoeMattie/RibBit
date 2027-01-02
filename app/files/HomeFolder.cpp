#include "HomeFolder.h"
#include "AppFolders.h"
#include "Paths.h"
#include "SongTemplate.h"
#include "songfile/storage/FileNames.h"

#include <algorithm>
#include <array>
#include <set>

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
    // Somebody has given temporary files a drive that has other things on it, too. A letter for a folder is no drive.
    if (const auto real = disk.resolved(around); real == real.root_path())
        return false;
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

// Also when the folder does not let anybody look, or when one of them is behind a link to a drive that is out.
bool mayHold(Disk& disk, const fs::path& folder, const FileKind& kind, IgnoreFile ignore = nullptr)
{
    std::vector<FileInFolder> files;
    std::vector<std::string> away;
    const auto isOne = [&](const std::string& name) { return isNamedLike(kind, name); };
    const auto counts = [&](const FileInFolder& file) {
        return isOne(file.name) && (ignore == nullptr || !ignore(disk, folder, file));
    };
    return !isNoFolder(disk, folder) &&
           (disk.list(folder, files) != DiskResult::done || std::ranges::any_of(files, counts) ||
            disk.listLinksToMissingDrives(folder, away) != DiskResult::done || std::ranges::any_of(away, isOne));
}

// Also in the folders inside it, as many steps down as `deep` says.
bool mayHoldInside(Disk& disk, const fs::path& folder, const FileKind& kind, int deep, IgnoreFile ignore = nullptr)
{
    if (deep == 0)
        return mayHold(disk, folder, kind);
    std::vector<std::string> inside;
    std::vector<std::string> away; // Each of them may lead to a folder with songs, whatever its name is.
    const auto holdsOne = [&](const std::string& name) {
        return mayHoldInside(disk, folder / pathOf(name), kind, deep - 1);
    };
    return !isNoFolder(disk, folder) &&
           (mayHold(disk, folder, kind, ignore) || disk.listFolders(folder, inside) != DiskResult::done ||
            std::ranges::any_of(inside, holdsOne) || disk.listLinksToMissingDrives(folder, away) != DiskResult::done ||
            !away.empty());
}

bool mayHoldWorkOfPerson(Disk& disk, const fs::path& home)
{
    const auto folders = AppFolders::in(home);
    constexpr int inFolders = 1, inFoldersOfKinds = 2; // Each kind of effect has its own folder around those.
    return mayHoldInside(disk, pathTo(folders.songs), songFile, inFolders, isShippedTemplate) ||
           mayHoldInside(disk, pathTo(folders.sounds), soundFile, inFolders) ||
           mayHoldInside(disk, pathTo(folders.effects), effectFile, inFoldersOfKinds);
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

// Those that take what a person makes.
std::array<fs::path, 4> foldersOfPerson(const fs::path& home)
{
    const auto folders = AppFolders::in(home);
    return {pathTo(folders.songs), pathTo(folders.exports), pathTo(folders.sounds), pathTo(folders.effects)};
}

// The home folder itself takes the note about the others, and it gets them if they are still missing.
std::set<fs::path> foldersToWriteIn(Disk& disk, const fs::path& home)
{
    std::set<fs::path> all{home};
    for (const auto& each : foldersOfPerson(home))
        if (disk.look(each) != Found::nothing)
            all.insert(each);
    return all;
}

// A virus scanner, a program that syncs or a slow stick can hold a folder for a moment. The scanner can also hold the
// file of a try that has worked, and Windows then refuses the next one. So no folder has to do it twice.
bool canHoldSongs(Disk& disk, const fs::path& home, const Clock& clock)
{
    auto left = foldersToWriteIn(disk, home);
    const auto end = clock.now() + std::chrono::seconds{1};
    while (std::erase_if(left, [&](const fs::path& folder) { return canWriteIn(disk, folder); }), !left.empty()) {
        if (clock.now() >= end)
            return false;
        clock.wait(std::chrono::milliseconds{250});
    }
    return true;
}
} // namespace

HomeFolder homeFolderFor(Disk& disk, const PlaceOfApp& place, const Clock& clock)
{
    if (!place.isOnWindows)
        return {.folder = place.documents, .whyDocuments = WhyDocuments::notOnWindows, .app = place.app};
    std::optional<bool> answer;
    const auto isOtherAdministrator = [&] {
        if (!answer)
            answer = place.isOtherAdministrator();
        return *answer;
    };
    const auto inDocuments = [&](WhyDocuments why) {
        return HomeFolder{.folder = place.documents,
                          .whyDocuments = why,
                          .isOfOtherPerson = isOtherAdministrator(),
                          .isOnOtherAccount = isOtherAdministrator(),
                          .app = place.app};
    };
    const auto isInsideZip = isInside(disk, place.app, place.temporary);
    const auto isNewCopy = !mayHoldWorkOfPerson(disk, place.app);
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
        if (place.rights == Rights::raised || isOtherAdministrator())
            return inDocuments(WhyDocuments::asAdministrator);
    }
    const auto canWrite = canHoldSongs(disk, place.app, clock);
    if (isNewCopy && !canWrite)
        return inDocuments(WhyDocuments::cannotWrite);
    return {.folder = place.app,
            .whyDocuments = {},
            .canWrite = canWrite,
            .isOfOtherPerson = !canWrite && isOtherAdministrator(),
            .isOnOtherAccount = isOtherAdministrator(),
            .app = place.app};
}

bool HomeFolder::isLasting() const
{
    const auto isOnlyThisTime =
        whyDocuments == WhyDocuments::insideZip || whyDocuments == WhyDocuments::asAdministrator;
    return canWrite && !isOnOtherAccount && !isOnlyThisTime;
}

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

void removeLeftTries(Disk& disk, const PlaceOfApp& place)
{
    if (!place.isOnWindows || !place.app.is_absolute()) // Nobody has tried it there, and it could be any folder.
        return;
    const auto removeIn = [&](const fs::path& folder) {
        for (const auto& attempt : triesIn(folder))
            static_cast<void>(disk.removeOurs(attempt, checksumOf({}))); // The next start tries again.
    };
    removeIn(place.app);
    std::ranges::for_each(foldersOfPerson(place.app), removeIn);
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
    place.isOtherAdministrator = isRunByOtherAdministrator;
#endif
    return place;
}

} // namespace iconsequence
