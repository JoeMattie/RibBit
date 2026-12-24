#include "OwnPresetsOnDisk.h"
#include "Paths.h"

#include <map>

namespace iconsequence {

namespace {
const juce::String unreadableSoundsSetting = "files.unreadableSounds";

std::string keyOf(const std::string& soundName)
{
    return toText(soundName).toLowerCase().toStdString();
}

Error stillReading()
{
    return {ErrorKind::refused, "Your own sounds are still being read. Try again in a moment."};
}
} // namespace

struct OwnPresetsOnDisk::Found {
    std::vector<Instrument> sounds;
    std::vector<SoundThatDidNotOpen> unreadable;
    std::vector<SaveEnd> news;
    std::optional<Error> error;
};

// What is on the disk, and every step that touches it.
class OwnPresetsOnDisk::Files {
public:
    Files(const AppFolders& folders, SoundRules soundRules)
        : folder(pathTo(folders.sounds)), rules(std::move(soundRules)), saver(realDisk(), pathTo(folders.saves))
    {
    }

    Found read()
    {
        Found found;
        found.news = saver.settle(); // First, because a save that a crash cut short can still give a file its name.
        auto read = readOwnSounds(realDisk(), folder, rules);
        if (!read) {
            found.error = read.error();
            return found;
        }
        found.unreadable = std::move(read.value().notOpened);
        for (auto& own : read.value().sounds) {
            found.sounds.push_back(own.sound);
            known.insert_or_assign(keyOf(own.sound.name), std::move(own));
        }
        return found;
    }

    SavedSound save(const Instrument& sound)
    {
        const auto old = known.find(keyOf(sound.name));
        return remember(
            saveOwnSound(realDisk(), saver, folder, sound, rules, old == known.end() ? nullptr : &old->second));
    }

    SavedSound rename(const std::string& name, const Instrument& renamed)
    {
        const auto old = known.find(keyOf(name));
        if (old == known.end()) // It could not be saved before.
            return save(renamed);
        auto saved = renameOwnSound(realDisk(), saver, folder, old->second, renamed.name, rules);
        if (saved.end.saved)
            known.erase(old);
        return remember(std::move(saved));
    }

    Status remove(const std::string& name)
    {
        const auto old = known.find(keyOf(name));
        if (old == known.end())
            return Done{};
        auto removed = removeOwnSound(realDisk(), old->second);
        if (removed)
            known.erase(old);
        return removed;
    }

    std::vector<SaveEnd> settle() { return saver.settle(); }
    void giveUp(const SaveEnd& save) { static_cast<void>(saver.giveUp(save)); } // If it fails, it is asked again.

private:
    SavedSound remember(SavedSound saved)
    {
        if (saved.sound)
            known.insert_or_assign(keyOf(saved.sound->sound.name), *saved.sound);
        return saved;
    }

    const std::filesystem::path folder;
    const SoundRules rules;
    FileSaver saver;
    std::map<std::string, OwnSound> known; // By name.
};

OwnPresetsOnDisk::OwnPresetsOnDisk(const AppFolders& folders, SoundRules rules, juce::PropertySet& appSettings,
                                   Ask askPerson)
    : settings(appSettings), ask(std::move(askPerson)), files(std::make_unique<Files>(folders, std::move(rules)))
{
    constexpr int millisecondsBetweenTries = 10'000;
    startTimer(millisecondsBetweenTries);
    background.run([this] { return files->read(); }, [this](const Found& found) { show(found); });
}

OwnPresetsOnDisk::~OwnPresetsOnDisk() = default;

void OwnPresetsOnDisk::show(const Found& found)
{
    for (const auto& sound : found.sounds)
        static_cast<void>(list.save(sound)); // In memory, that always works.
    isRead = true;
    changes.sendChangeMessage();
    if (found.error)
        ask(questions::soundsNotRead(*found.error), {});
    tellAboutUnreadable(found.unreadable);
    tell(found.news);
}

const Instrument* OwnPresetsOnDisk::find(const std::string& name) const
{
    const auto found =
        std::ranges::find_if(all(), [&](const Instrument& sound) { return isSameName(sound.name, name); });
    return found == all().end() ? nullptr : &*found;
}

Status OwnPresetsOnDisk::save(Instrument sound)
{
    if (!isRead)
        return stillReading();
    background.run([this, sound] { return files->save(sound); },
                   [this, name = sound.name](const SavedSound& saved) {
                       if (!saved.end.saved)
                           ask(questions::soundNotSaved(toText(name), saved.end.error), {});
                   });
    return list.save(std::move(sound));
}

Status OwnPresetsOnDisk::rename(const std::string& name, const std::string& newName)
{
    if (!isRead)
        return stillReading();
    if (auto renamed = list.rename(name, newName); !renamed)
        return renamed;
    background.run([this, name, renamed = *find(newName)] { return files->rename(name, renamed); },
                   [this, name, newName](const SavedSound& saved) {
                       if (saved.oldOneStays)
                           ask(questions::oldSoundStays(toText(name), toText(newName)), {});
                       if (saved.end.saved)
                           return;
                       if (find(name) == nullptr && list.rename(newName, name))
                           changes.sendChangeMessage();
                       ask(questions::soundNotRenamed(toText(name), saved.end.error), {});
                   });
    return Done{};
}

Status OwnPresetsOnDisk::remove(const std::string& name)
{
    if (!isRead)
        return stillReading();
    const auto* found = find(name);
    const auto removed = found != nullptr ? *found : Instrument{};
    if (auto isGone = list.remove(name); !isGone)
        return isGone;
    background.run([this, name] { return files->remove(name); },
                   [this, removed](const Status& isGone) {
                       if (isGone)
                           return;
                       if (find(removed.name) == nullptr && list.save(removed))
                           changes.sendChangeMessage();
                       ask(questions::soundNotDeleted(toText(removed.name), isGone.error()), {});
                   });
    return Done{};
}

void OwnPresetsOnDisk::timerCallback()
{
    if (!background.isRunning()) // A slow drive must not collect a queue of these.
        background.run([this] { return files->settle(); }, [this](const std::vector<SaveEnd>& news) { tell(news); });
}

void OwnPresetsOnDisk::tell(const std::vector<SaveEnd>& news)
{
    for (const auto& end : news) {
        const auto giveUp = [this, end] {
            background.run([this, end] { return files->giveUp(end), true; }, [](bool) {});
        };
        if (!end.finished)
            ask(questions::trouble({.kind = KeeperTrouble::Kind::saveNotFinished, .error = end.error, .save = end}),
                {{}, giveUp});
        else if (!end.leftThere.empty())
            ask(questions::trouble({.kind = KeeperTrouble::Kind::filesLeft, .error = end.error, .save = end}), {});
        else
            ask(questions::saveEndedLater(end), {});
    }
}

// Once for the same files, and not at every start.
void OwnPresetsOnDisk::tellAboutUnreadable(const std::vector<SoundThatDidNotOpen>& unreadable)
{
    juce::StringArray lines;
    for (const auto& [file, error] : unreadable)
        lines.add(fileOf(file).getFileName() + ": " + toText(error.message));
    const auto all = lines.joinIntoString("\n");
    if (settings.getValue(unreadableSoundsSetting) == all)
        return;
    settings.setValue(unreadableSoundsSetting, all);
    if (!lines.isEmpty())
        ask(questions::soundsNotOpened(lines), {});
}

} // namespace iconsequence
