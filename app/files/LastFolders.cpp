#include "LastFolders.h"
#include "Paths.h"
#include "songfile/storage/FolderNote.h"

namespace iconsequence {

namespace {
// Copies of the app without a home folder of their own use the setting itself, and only that. All copies share the
// settings, and what somebody chose in another one does not count here.
juce::String nameInHomeSetting(const juce::String& setting)
{
    return setting + "InHome";
}
juce::String elsewhereSetting(const juce::String& setting)
{
    return setting + "Elsewhere";
}
juce::String chosenInSetting(const juce::String& setting) // The home folder of the copy that chose it.
{
    return setting + "ChosenIn";
}

bool isInside(const juce::File& folder, const juce::File& home)
{
    return home != juce::File{} && (folder == home || folder.isAChildOf(home));
}

bool isHome(const juce::File& folder)
{
    return realDisk().look(noteIn(pathTo(folder))) == Found::file;
}

// The home folder of any copy of the app that this one is in. Empty when there is none.
juce::File homeAround(const juce::File& folder, const juce::File& homeInDocuments)
{
    if (isInside(folder, homeInDocuments))
        return homeInDocuments;
    auto around = folder;
    while (!isHome(around) && !around.isRoot())
        around = around.getParentDirectory();
    return isHome(around) ? around : juce::File{};
}

juce::File inOwnHome(const juce::File& folder, const juce::File& home, const juce::File& homeInDocuments)
{
    if (home == juce::File{} || folder == juce::File{} || isInside(folder, home))
        return folder;
    const auto other = homeAround(folder, homeInDocuments);
    return other == juce::File{} ? folder : home.getChildFile(folder.getRelativePathFrom(other));
}
} // namespace

LastFolders::LastFolders(juce::PropertySet& appSettings, const AppFolders& folders)
    : settings(appSettings),
      home(folders.home),
      homeInDocuments(folders.homeInDocuments),
      homeForNewFiles(folders.homeTakesFiles ? home : homeInDocuments)
{
}

void LastFolders::remember(const juce::String& setting, const juce::File& used)
{
    const auto folder = used.getParentDirectory();
    if (home == juce::File{})
        return settings.setValue(setting, folder.getFullPathName());
    if (isInside(folder, home)) {
        settings.setValue(nameInHomeSetting(setting), folder.getRelativePathFrom(home).replaceCharacter('\\', '/'));
        settings.removeValue(elsewhereSetting(setting));
        settings.removeValue(chosenInSetting(setting));
    } else {
        settings.setValue(elsewhereSetting(setting), folder.getFullPathName());
        settings.setValue(chosenInSetting(setting), home.getFullPathName());
        settings.removeValue(nameInHomeSetting(setting));
    }
}

std::function<juce::File()> LastFolders::find(const juce::String& setting) const
{
    const auto name = settings.getValue(nameInHomeSetting(setting));
    if (home != juce::File{} && name.isNotEmpty())
        return [folder = home.getChildFile(name)] { return folder; };
    const auto path = settings.getValue(home == juce::File{} ? setting : elsewhereSetting(setting));
    const auto counts = home == juce::File{} || settings.getValue(chosenInSetting(setting)) == home.getFullPathName();
    if (!counts || !juce::File::isAbsolutePath(path))
        return [] { return juce::File{}; };
    const auto folder = juce::File{path};
    if (isInside(folder, homeForNewFiles))
        return [folder] { return folder; };
    return [folder, own = home, documents = homeInDocuments] { return inOwnHome(folder, own, documents); };
}

juce::File LastFolders::forNewFiles(const juce::File& folder) const
{
    if (homeForNewFiles != home && isInside(folder, home)) // Nobody may have been able to leave a note in it.
        return homeForNewFiles.getChildFile(folder.getRelativePathFrom(home));
    return inOwnHome(folder, homeForNewFiles, homeInDocuments);
}

juce::File LastFolders::besides(const juce::File& file) const
{
    return forNewFiles(file.getParentDirectory()).getChildFile(file.getFileName());
}

HomeOfSongs homeOf(Disk& disk, const AppFolders& folders)
{
    const auto home = pathTo(folders.home);
    // The same folder can have two names, such as a short one or one that leads through a link.
    const auto isInDocuments =
        folders.home == folders.homeInDocuments || disk.isSameFile(home, pathTo(folders.homeInDocuments)) == true;
    return {home, isInDocuments};
}

UserFolders userFolders(const AppFolders& folders)
{
    return {.user = pathTo(juce::File::getSpecialLocation(juce::File::userHomeDirectory)),
            .documents = pathTo(juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)),
            .places = pathTo(folders.usedHomes.getParentDirectory())};
}

} // namespace iconsequence
