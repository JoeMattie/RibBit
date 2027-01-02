#include "LastFolders.h"
#include "Paths.h"
#include "SongTemplate.h"
#include "songfile/storage/FolderNote.h"

namespace iconsequence {

namespace {
// Copies of the app without a home folder of their own use the setting itself, and only that. All copies share the
// settings, and what somebody chose in another one does not count here.
//
// The others use one more setting. It has the way from the home folder, or else the whole path and, in a second line,
// the home folder of the copy that chose it. All of that is in one, so that two open copies cannot mix their folders.
juce::String withHomeSetting(const juce::String& setting)
{
    return setting + "WithHome";
}

bool isHome(const juce::File& folder)
{
    return realDisk().look(noteIn(pathTo(folder))) == Found::file;
}

juce::File inOwnHome(const juce::File& folder, const juce::File& home, const juce::File& homeInDocuments)
{
    if (home == juce::File{} || folder == juce::File{} || liesIn(folder, home))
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
    settings.setValue(withHomeSetting(setting), liesIn(folder, home)
                                                    ? folder.getRelativePathFrom(home).replaceCharacter('\\', '/')
                                                    : folder.getFullPathName() + "\n" + home.getFullPathName());
}

void LastFolders::forget(const juce::String& setting)
{
    settings.removeValue(home == juce::File{} ? setting : withHomeSetting(setting));
}

LastFolders::Kept LastFolders::read(const juce::String& setting) const
{
    const auto all = settings.getValue(home == juce::File{} ? setting : withHomeSetting(setting));
    const auto path = home == juce::File{} ? all : all.upToFirstOccurrenceOf("\n", false, false);
    const auto chosenIn = all.fromFirstOccurrenceOf("\n", false, false);
    if (home != juce::File{} && path.isNotEmpty() && chosenIn.isEmpty())
        return {home.getChildFile(path), true};
    const auto counts = home == juce::File{} || chosenIn == home.getFullPathName();
    return {counts && juce::File::isAbsolutePath(path) ? juce::File{path} : juce::File{}, false};
}

std::function<juce::File()> LastFolders::find(const juce::String& setting) const
{
    const auto kept = read(setting);
    if (kept.isFromHome || kept.folder == juce::File{} || liesIn(kept.folder, homeForNewFiles))
        return [folder = kept.folder] { return folder; };
    return
        [folder = kept.folder, own = home, documents = homeInDocuments] { return inOwnHome(folder, own, documents); };
}

juce::File LastFolders::findInside(const juce::File& folder, const juce::String& setting) const
{
    const auto last = read(setting).folder;
    return liesIn(last, folder) ? last : juce::File{};
}

juce::File LastFolders::forNewFiles(const juce::File& folder) const
{
    if (homeForNewFiles != home && liesIn(folder, home)) // Nobody may have been able to leave a note in it.
        return homeForNewFiles.getChildFile(folder.getRelativePathFrom(home));
    return inOwnHome(folder, homeForNewFiles, homeInDocuments);
}

juce::File LastFolders::besides(const juce::File& file) const
{
    return forNewFiles(file.getParentDirectory()).getChildFile(file.getFileName());
}

juce::File homeAround(const juce::File& folder, const juce::File& homeInDocuments)
{
    if (liesIn(folder, homeInDocuments))
        return homeInDocuments;
    const auto realDocuments = fileOf(realDisk().resolved(pathTo(homeInDocuments)));
    if (homeInDocuments != juce::File{} && liesIn(folder, realDocuments))
        return realDocuments;
    auto around = folder;
    while (!isHome(around) && !around.isRoot())
        around = around.getParentDirectory();
    return isHome(around) ? around : juce::File{};
}

HomeOfSongs homeOf(Disk& disk, const AppFolders& folders)
{
    const auto home = pathTo(folders.home);
    // The same folder can have two names, such as a short one or one that leads through a link.
    const auto isInDocuments =
        folders.home == folders.homeInDocuments || disk.isSameFile(home, pathTo(folders.homeInDocuments)) == true;
    return {home, isInDocuments, {}, isInDocuments ? nullptr : isShippedTemplate};
}

UserFolders userFolders(const AppFolders& folders)
{
    return {.user = pathTo(juce::File::getSpecialLocation(juce::File::userHomeDirectory)),
            .documents = pathTo(juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)),
            .places = pathTo(folders.usedHomes.getParentDirectory())};
}

} // namespace iconsequence
