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

struct PathParts {
    std::string root;
    std::vector<std::string> names;
};

PathParts partsOf(const std::filesystem::path& path)
{
    const auto text = textOf(path);
    PathParts parts;
    auto root = textOf(path.root_name());
    std::size_t start = 0;
    const auto isLetter = [](char letter) {
        return (letter >= 'A' && letter <= 'Z') || (letter >= 'a' && letter <= 'z');
    };
    if (!root.empty()) {
        parts.root = std::move(root);
        start = parts.root.size();
    } else if (text.size() >= 2 && isLetter(text[0]) && text[1] == ':') {
        parts.root = text.substr(0, 2);
        start = 2;
    } else if (!text.empty() && (text[0] == '/' || text[0] == '\\')) {
        parts.root = "/";
        start = 1;
    }
    std::string name;
    for (std::size_t at = start; at <= text.size(); ++at) {
        const char letter = at < text.size() ? text[at] : '/';
        if (letter != '/' && letter != '\\') {
            name += letter;
            continue;
        }
        if (!name.empty() && name != ".") {
            if (name == ".." && !parts.names.empty())
                parts.names.pop_back();
            else
                parts.names.push_back(std::move(name));
        }
        name.clear();
    }
    return parts;
}

bool isFolderInsideResolved(Disk& disk, const std::filesystem::path& inner, const std::filesystem::path& outer)
{
    return isFolderInside(disk.resolved(inner), disk.resolved(outer));
}

// A sound's folder is also gone when the app may not list it, so that its sounds cannot be read.
bool isThereFor(Disk& disk, const std::filesystem::path& folder, bool listsSounds)
{
    if (disk.look(folder) != Found::folder)
        return false;
    if (!listsSounds)
        return true;
    std::vector<FileInFolder> files;
    return disk.list(folder, files) == DiskResult::done;
}

struct Tried {
    juce::String whyNot = "The drive does not answer.";
    bool isUsual = false;
};

struct UsualFolder {
    std::filesystem::path path;
    juce::String files;
};

Tried tryFolder(Disk& disk, const std::filesystem::path& folder, const UsualFolder& own,
                const juce::String& whyNotInUsual, const std::optional<UsualFolder>& ofOtherList)
{
    const auto& usual = own.path;
    if (disk.look(folder) != Found::folder)
        return {"The app cannot reach it."};
    if (isOneFolder(disk, folder, usual))
        return {{}, true};
    if (whyNotInUsual.isNotEmpty() && isFolderInsideResolved(disk, folder, usual))
        return {whyNotInUsual};
    if (whyNotInUsual.isNotEmpty() && isFolderInsideResolved(disk, usual, folder))
        return {"It holds the usual folder, so it cannot be used for your " + own.files + "."};
    if (ofOtherList) {
        const bool isThatOne = isOneFolder(disk, folder, ofOtherList->path);
        if (isThatOne || isFolderInsideResolved(disk, folder, ofOtherList->path))
            return {(isThatOne ? "It is the usual folder for your " : "It is in the usual folder for your ") +
                    ofOtherList->files + ", so it cannot be used for your " + own.files + "."};
    }
    if (!disk.canSaveSafely(folder))
        return {"Files cannot be saved safely on this drive. On a Mac, that is so for some network drives."};
    return {canWriteIn(disk, folder) ? "" : "The app may not save files in it."};
}
} // namespace

bool isFolderInside(const std::filesystem::path& inner, const std::filesystem::path& outer)
{
    const auto inside = partsOf(inner);
    const auto around = partsOf(outer);
    if (inside.root.empty() != around.root.empty())
        return false;
    if (!inside.root.empty() && !juce::String{inside.root}.equalsIgnoreCase(juce::String{around.root}))
        return false;
    if (inside.names.size() <= around.names.size())
        return false;
    for (std::size_t at = 0; at < around.names.size(); ++at)
        if (!haveSameName(pathOf(around.names[at]), pathOf(inside.names[at])))
            return false;
    return true;
}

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
    looking.ask(
        [&disk = browsed.disk, folder = pathTo(now.chosen), listsSounds = whyNotInUsual.isNotEmpty()] {
            return isThereFor(disk, folder, listsSounds);
        },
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
    const auto usualOf = [](const ChosenFolder& one) { return UsualFolder{pathTo(one.now.usual), one.files}; };
    const auto other = otherList != nullptr ? std::optional{usualOf(*otherList)} : std::nullopt;
    trying.ask([&disk = browsed.disk, folder = pathTo(folder), own = usualOf(*this), whyNotInUsual = whyNotInUsual,
                other] { return tryFolder(disk, folder, own, whyNotInUsual, other); },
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
