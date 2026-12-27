#include "ChosenFolder.h"
#include "HomeFolder.h"
#include "Paths.h"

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

struct Tried {
    juce::String whyNot = "The drive does not answer.";
    bool isUsual = false;
};

Tried tryFolder(Disk& disk, const std::filesystem::path& folder, const std::filesystem::path& usual)
{
    if (disk.look(folder) != Found::folder)
        return {"The app cannot reach it."};
    if (isOneFolder(disk, folder, usual))
        return {{}, true};
    if (!disk.canRenameSafely(folder))
        return {"Files cannot be saved safely on this drive. On a Mac, that is so for many sticks and network drives."};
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
    waitForLook.changed = waitForTry.changed = [] {}; // Only the end of the wait matters here.
}

void ChosenFolder::look(std::function<void()> then)
{
    looking.forget();
    waitForLook.end();
    if (now.chosen == juce::File{}) {
        if (then)
            then();
        return;
    }
    const auto once = std::make_shared<std::function<void()>>(std::move(then));
    const auto found = [this, once](bool isGone) {
        waitForLook.end();
        setGone(isGone);
        if (*once)
            std::exchange(*once, nullptr)();
    };
    waitForLook.gaveUp = [found] { found(true); };
    waitForLook.begin(browsed, true);
    looking.ask([&disk = browsed.disk, folder = pathTo(now.chosen)] { return disk.look(folder) == Found::folder; },
                [found](bool isThere) { found(!isThere); });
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
    waitForTry.begin(browsed, true);
    trying.ask([&disk = browsed.disk, folder = pathTo(folder),
                usual = pathTo(now.usual)] { return tryFolder(disk, folder, usual); },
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
}

void ChosenFolder::setGone(bool isGone)
{
    if (std::exchange(now.isGone, isGone) != isGone)
        changes.sendChangeMessage();
}

} // namespace iconsequence
