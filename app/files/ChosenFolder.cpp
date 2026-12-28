#include "ChosenFolder.h"
#include "HomeFolder.h"
#include "Paths.h"
#include "songfile/storage/Places.h"

namespace iconsequence {

namespace {
juce::File fromSetting(const juce::String& kept, const juce::File& home)
{
    if (juce::File::isAbsolutePath(kept))
        return juce::File{kept};
    return kept.isEmpty() || home == juce::File{} ? juce::File{} : home.getChildFile(kept);
}

juce::String toSetting(const juce::File& folder, const juce::File& home)
{
    return liesIn(folder, home) ? folder.getRelativePathFrom(home).replaceCharacter('\\', '/')
                                : folder.getFullPathName();
}

// Whether `inner` is in `outer`, at any depth, also through a link and in another upper or lower case.
bool isInsideFolder(Disk& disk, const std::filesystem::path& inner, const std::filesystem::path& outer)
{
    const auto realOuter = disk.resolved(outer);
    const auto realInner = disk.resolved(inner);
    if (realOuter.empty() || realInner.empty())
        return false;
    auto around = realOuter.begin();
    auto at = realInner.begin();
    for (; around != realOuter.end(); ++around, ++at)
        if (at == realInner.end() || !haveSameName(*around, *at))
            return false;
    return at != realInner.end();
}

bool isThereAndListed(Disk& disk, const std::filesystem::path& folder)
{
    if (disk.look(folder) != Found::folder)
        return false;
    std::vector<FileInFolder> files;
    std::vector<std::string> folders, links;
    return disk.list(folder, files) == DiskResult::done &&
           disk.listFolders(folder, folders) == DiskResult::done &&
           disk.listLinksToMissingDrives(folder, links) == DiskResult::done;
}

struct Tried {
    juce::String whyNot = "The drive does not answer.";
    bool isUsual = false;
};

Tried tryFolder(Disk& disk, const std::filesystem::path& folder, const std::filesystem::path& usual,
                const juce::String& whyNotInUsual)
{
    if (disk.look(folder) != Found::folder)
        return {"The app cannot reach it."};
    if (isOneFolder(disk, folder, usual))
        return {{}, true};
    if (whyNotInUsual.isNotEmpty() && isInsideFolder(disk, folder, usual))
        return {whyNotInUsual};
    if (whyNotInUsual.isNotEmpty() && isInsideFolder(disk, usual, folder))
        return {"It holds the usual folder, so it cannot be used for your sounds."};
    if (!disk.canSaveSafely(folder))
        return {"Files cannot be saved safely on this drive. On a Mac, that is so for some network drives."};
    return {canWriteIn(disk, folder) ? "" : "The app may not save files in it."};
}
} // namespace

ChosenFolder::ChosenFolder(juce::String itsFiles, juce::PropertySet& appSettings, juce::String nameOfSetting,
                           const juce::File& homeFolder, const juce::File& usual, const BrowsedDisk& disk)
    : files(std::move(itsFiles)),
      settings(appSettings),
      setting(std::move(nameOfSetting)),
      home(homeFolder),
      browsed(disk),
      now{.usual = usual, .chosen = fromSetting(settings.getValue(setting), home)}
{
    waitForLook.gaveUp = [this] { found(true); };
    for (auto* wait : {&waitForLook, &waitForTry})
        wait->changed = [this, wait] {
            if (wait->isOn() && takesLong) // Else it has just ended.
                takesLong();
        };
}

void ChosenFolder::look(std::function<void()> then)
{
    if (then)
        afterLook.push_back(std::move(then));
    if (now.chosen == juce::File{})
        return hasLooked();
    if (waitForLook.isOn()) {
        if (waitForLook.text().isNotEmpty() && takesLong)
            takesLong();
        return;
    }
    waitForLook.begin(browsed);
    looking.ask([&disk = browsed.disk, folder = pathTo(now.chosen)] { return isThereAndListed(disk, folder); },
                [this](bool isThere) { found(!isThere); });
}

void ChosenFolder::lookBeforeUse(std::function<void()> then)
{
    const auto owesAnswer = looking.isWaiting() && !waitForLook.isOn();
    owesAnswer ? then() : look(std::move(then));
}

void ChosenFolder::found(bool isGone)
{
    waitForLook.end();
    if (std::exchange(now.isGone, isGone) != isGone)
        changes.sendChangeMessage();
    hasLooked();
}

void ChosenFolder::hasLooked()
{
    if (onLook)
        onLook();
    for (const auto& then : std::exchange(afterLook, {}))
        then();
}

void ChosenFolder::choose(const juce::File& folder, std::function<void(const juce::String&)> then)
{
    const auto end = [this, folder, then = std::move(then)](const Tried& tried) {
        waitForTry.end();
        trying.forget();
        if (tried.whyNot.isEmpty())
            keep(tried.isUsual ? juce::File{} : folder);
        then(tried.whyNot);
    };
    waitForTry.gaveUp = [end] { end({}); };
    waitForTry.begin(browsed);
    trying.ask([&disk = browsed.disk, folder = pathTo(folder), usual = pathTo(now.usual),
                whyNotInUsual = whyNotInUsual] { return tryFolder(disk, folder, usual, whyNotInUsual); },
               end);
}

void ChosenFolder::useUsual()
{
    keep({});
}

void ChosenFolder::keep(const juce::File& chosen)
{
    looking.forget(); // That was about another folder.
    waitForLook.end();
    now.chosen = chosen;
    now.isGone = false;
    if (chosen == juce::File{})
        settings.removeValue(setting);
    else
        settings.setValue(setting, toSetting(chosen, home));
    if (onChoice)
        onChoice();
    changes.sendChangeMessage();
    hasLooked();
}

} // namespace iconsequence
