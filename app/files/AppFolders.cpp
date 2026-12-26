#include "AppFolders.h"
#include "HomeFolder.h"
#include "Paths.h"
#include "songfile/format/FileKind.h"

namespace iconsequence {

namespace {
juce::File privateData()
{
#if JUCE_WINDOWS
    // Not the folder that Windows copies to other computers, because recovery copies belong to this one.
    return juce::File::getSpecialLocation(juce::File::windowsLocalAppData);
#elif JUCE_MAC
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Application Support");
#else
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
#endif
}
} // namespace

AppFolders AppFolders::ofThisUser()
{
    return forApp(realDisk(), PlaceOfApp::ofThisApp());
}

AppFolders AppFolders::forApp(Disk& disk, const PlaceOfApp& place)
{
    const auto found = homeFolderFor(disk, place);
    auto folders = in(found.folder);
    folders.found = found;
    if (!place.isOnWindows) // A Mac keeps everything in Documents, and there is never another folder with songs.
        return folders;
    folders.home = fileOf(found.folder);
    folders.homeInDocuments = fileOf(place.documents);
    folders.homeTakesFiles = found.canWrite;
    return folders;
}

AppFolders AppFolders::in(const std::filesystem::path& folder)
{
    const auto theirs = fileOf(folder);
    const auto ofTheApp = privateData().getChildFile(toText(neutralName));
    return {.songs = theirs.getChildFile("Songs"),
            .exports = theirs.getChildFile("Exports"),
            .sounds = theirs.getChildFile("Sounds"),
            .recovery = ofTheApp.getChildFile("Recovery"),
            .saves = ofTheApp.getChildFile("Saves"),
            .usedHomes = ofTheApp.getChildFile("Places").getChildFile("used-folders"),
            .spareSongs = ofTheApp.getChildFile("Spare")};
}

std::vector<std::filesystem::path> songsFolders(const AppFolders& folders)
{
    const auto inDocuments = folders.homeInDocuments.getChildFile(folders.songs.getFileName());
    if (folders.homeTakesFiles || inDocuments == folders.songs)
        return {pathTo(folders.songs)};
    return {pathTo(folders.songs), pathTo(inDocuments)};
}

bool isOneFolder(Disk& disk, const std::filesystem::path& one, const std::filesystem::path& other)
{
    // Some network drives cannot compare two folders, but they can say where each name leads.
    return one == other || disk.isSameFile(one, other).value_or(disk.resolved(one) == disk.resolved(other));
}

} // namespace iconsequence
