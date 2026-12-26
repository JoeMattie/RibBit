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

AppFolders AppFolders::forApp(Disk&, const PlaceOfApp& place)
{
    // Not homeFolderFor() yet: a release with that must also bring over the songs in Documents.
    return in(place.documents);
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
            .spareSongs = ofTheApp.getChildFile("Spare")};
}

} // namespace iconsequence
