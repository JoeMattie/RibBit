#include "OwnPresetsOnDisk.h"
#include "Paths.h"
#include "songfile/format/SoundText.h"

#include <map>
#include <set>

namespace iconsequence {

namespace {
const juce::String unreadableSoundsSetting = "files.unreadableSounds";

// The folder and the name. The case of the letters in a name does not count.
using Key = std::pair<std::string, std::string>;

Key keyOf(const OwnPresetId& id)
{
    return {id.folder, toText(id.name).toLowerCase().toStdString()};
}

Error stillReading()
{
    return {ErrorKind::refused, "Your own sounds are still being read. Try again in a moment."};
}
} // namespace

struct OwnPresetsOnDisk::Found {
    std::vector<OwnPreset> sounds;
    std::vector<SoundThatDidNotOpen> unreadable;
    std::vector<SaveEnd> news;
    std::optional<Error> error;
};

struct OwnPresetsOnDisk::Saved {
    SavedSound sound;
    std::vector<SaveEnd> news; // About earlier tries and other files.
};

// What is on the disk, and every step that touches it.
class OwnPresetsOnDisk::Files {
public:
    struct Renamed {
        Saved renamed;
        std::optional<Saved> written; // The sound as the list shows it, when that was still to be written.
    };

    Files(Disk& usedDisk, const AppFolders& folders, SoundRules soundRules)
        : disk(usedDisk),
          allSounds(pathTo(folders.sounds)),
          rules(std::move(soundRules)),
          saver(disk, pathTo(folders.saves))
    {
    }

    Found read()
    {
        Found found;
        found.news = settleSaver(); // First, because a save that a crash cut short can still give a file its name.
        if (const auto wasRead = read({}, found); !wasRead) {
            found.error = wasRead.error();
            return found;
        }
        std::vector<std::string> names;
        static_cast<void>(disk.listFolders(allSounds, names)); // When there is no folder yet, there are none in it.
        std::ranges::sort(names);
        for (const auto& name : names)
            if (const auto wasRead = name.starts_with('.') ? Status{Done{}} : read(name, found); !wasRead)
                found.unreadable.push_back({pathOf(name), wasRead.error()});
        return found;
    }

    Saved save(const OwnPreset& preset)
    {
        const auto key = keyOf(preset.id());
        const auto number = startSave(key);
        const auto old = known.find(key);
        const auto* inPlaceOf = old == known.end() ? nullptr : &old->second;
        auto saved = saveOwnSound(disk, saver, pathOf(preset.folder), preset.sound, rules, inPlaceOf);
        if (saved.end.saved) {
            behindList.erase(key);
            newestKnown[key] = number;
        } else {
            behindList.insert(key);
        }
        if (!saved.end.finished && !saved.end.note.empty())
            waiting.insert_or_assign(saved.end.note, WaitingSave{preset.sound, key, number});
        return remember(preset.folder, std::move(saved));
    }

    Renamed rename(const OwnPresetId& id, const OwnPreset& renamed)
    {
        const auto oldKey = keyOf(id);
        const auto old = known.find(oldKey);
        if (old == known.end()) // It could not be saved before.
            return {save(renamed), std::nullopt};
        const auto newKey = keyOf(renamed.id());
        const auto number = startSave(newKey);
        auto saved = renameOwnSound(disk, saver, pathOf(id.folder), old->second, renamed.sound.name, rules);
        Instrument renamedSound = old->second.sound;
        renamedSound.name = renamed.sound.name;
        if (saved.end.saved)
            newestKnown[newKey] = number;
        if (!saved.end.finished && !saved.end.note.empty())
            waiting.insert_or_assign(saved.end.note, WaitingSave{std::move(renamedSound), newKey, number});
        if (!saved.end.saved)
            return {remember(id.folder, std::move(saved)), std::nullopt};
        known.erase(old);
        auto ended = remember(id.folder, std::move(saved));
        if (behindList.erase(oldKey) == 0)
            return {std::move(ended), std::nullopt};
        auto written = save(renamed);
        return {std::move(ended), std::move(written)};
    }

    Status remove(const OwnPresetId& id)
    {
        const auto key = keyOf(id);
        const auto old = known.find(key);
        if (old == known.end()) {
            behindList.erase(key);
            return Done{};
        }
        auto removed = removeOwnSound(disk, old->second);
        if (removed) {
            known.erase(old);
            behindList.erase(key);
        }
        return removed;
    }

    std::vector<SaveEnd> settle() { return settleSaver(); }
    std::optional<SaveEnd> giveUp(const SaveEnd& save)
    {
        auto left = saver.giveUp(save);
        if (left)
            applyEnd(*left);
        return left;
    }
    void filesWereShown(const SaveEnd& save) { saver.filesWereShown(save); }

private:
    struct WaitingSave {
        Instrument sound;
        Key key;
        std::uint64_t number = 0;
    };

    std::uint64_t startSave(const Key& key)
    {
        const auto number = ++nextSaveNumber;
        newestStarted[key] = number;
        return number;
    }

    std::vector<SaveEnd> settleSaver()
    {
        auto news = saver.settle();
        for (const auto& end : news)
            applyEnd(end);
        return news;
    }

    void applyEnd(const SaveEnd& end)
    {
        const auto found = waiting.find(end.note);
        if (found == waiting.end())
            return;
        const auto saved = found->second;
        if (end.saved && end.content) {
            const auto knownNumber = newestKnown.find(saved.key);
            if (knownNumber == newestKnown.end() || saved.number > knownNumber->second) {
                known.insert_or_assign(saved.key,
                                       OwnSound{finishedSound(saved.sound, rules), {}, end.file, *end.content});
                newestKnown[saved.key] = saved.number;
            }
            const auto started = newestStarted.find(saved.key);
            if (started != newestStarted.end() && started->second == saved.number)
                behindList.erase(saved.key);
        }
        if (end.finished)
            waiting.erase(found);
    }
    std::filesystem::path pathOf(const std::string& folder) const
    {
        return folder.empty() ? allSounds : allSounds / iconsequence::pathOf(folder);
    }

    Status read(const std::string& folder, Found& found)
    {
        auto read = readOwnSounds(disk, pathOf(folder), rules);
        if (!read)
            return read.error();
        std::ranges::move(read.value().notOpened, std::back_inserter(found.unreadable));
        for (auto& own : read.value().sounds) {
            found.sounds.push_back({own.sound, folder});
            known.insert_or_assign(keyOf(found.sounds.back().id()), std::move(own));
        }
        return Done{};
    }

    Saved remember(const std::string& folder, SavedSound saved)
    {
        if (saved.sound)
            known.insert_or_assign(keyOf({saved.sound->sound.name, folder}), *saved.sound);
        // A save that is not finished is told first, and tried again later.
        auto news = saved.end.finished ? settleSaver() : std::vector<SaveEnd>{};
        return {std::move(saved), std::move(news)};
    }

    Disk& disk;
    const std::filesystem::path allSounds;
    const SoundRules rules;
    FileSaver saver;
    std::map<Key, OwnSound> known;
    std::set<Key> behindList; // Their last save failed, so the list shows something newer than the file.
    std::map<std::filesystem::path, WaitingSave> waiting; // Unfinished saves, by the note of the SaveEnd.
    std::map<Key, std::uint64_t> newestStarted;
    std::map<Key, std::uint64_t> newestKnown;
    std::uint64_t nextSaveNumber = 0;
};

OwnPresetsOnDisk::OwnPresetsOnDisk(const AppFolders& folders, SoundRules rules, juce::PropertySet& appSettings,
                                   Ask askPerson, Disk& disk)
    : settings(appSettings), ask(std::move(askPerson)), files(std::make_unique<Files>(disk, folders, std::move(rules)))
{
    constexpr int millisecondsBetweenTries = 10'000;
    startTimer(millisecondsBetweenTries);
    background.run([this] { return files->read(); }, [this](const Found& found) { show(found); });
}

OwnPresetsOnDisk::~OwnPresetsOnDisk() = default;

void OwnPresetsOnDisk::show(const Found& found)
{
    for (const auto& preset : found.sounds)
        static_cast<void>(list.save(preset)); // In memory, that always works.
    isRead = true;
    changes.sendChangeMessage();
    if (found.error)
        ask(questions::soundsNotRead(*found.error), {});
    tellAboutUnreadable(found.unreadable);
    tell(found.news);
}

const OwnPreset* OwnPresetsOnDisk::find(const OwnPresetId& id) const
{
    const auto found = std::ranges::find_if(all(), [&](const OwnPreset& own) { return isSamePreset(own.id(), id); });
    return found == all().end() ? nullptr : &*found;
}

// Work that makes the files follow the list. The app does not close before it is done.
template <typename Work, typename Then>
void OwnPresetsOnDisk::changeFiles(Work work, Then then)
{
    ++changesRunning;
    background.run(std::move(work), [this, then = std::move(then)](const auto& answer) {
        --changesRunning;
        then(answer);
    });
}

Status OwnPresetsOnDisk::save(OwnPreset preset)
{
    if (!isRead)
        return stillReading();
    write(preset);
    return list.save(std::move(preset));
}

void OwnPresetsOnDisk::write(const OwnPreset& preset)
{
    changeFiles([this, preset] { return files->save(preset); },
                [this, id = preset.id()](const Saved& saved) {
                    const auto& end = saved.sound.end;
                    rememberEnd(id, end);
                    if (!end.saved && end.finished && !isFinishing) // Or else finish() asks about it.
                        ask(questions::soundNotSaved(toText(id.name), end.error), {});
                    tellAboutFilesOf(end);
                    tell(saved.news);
                });
}

Status OwnPresetsOnDisk::rename(const OwnPresetId& id, const std::string& newName)
{
    if (!isRead)
        return stillReading();
    if (auto renamed = list.rename(id, newName); !renamed)
        return renamed;
    const OwnPresetId newId{newName, id.folder};
    changeFiles([this, id, renamed = *find(newId)] { return files->rename(id, renamed); },
                [this, id, newId](const auto& result) {
                    const auto& renamed = result.renamed;
                    const auto& end = renamed.sound.end;
                    if (renamed.sound.oldOneStays)
                        ask(questions::oldSoundStays(toText(id.name), toText(newId.name)), {});
                    tellAboutFilesOf(end);
                    tell(renamed.news);
                    if (end.saved) {
                        if (!result.written)
                            return rememberEnd(id, end);
                        const auto& written = *result.written;
                        const auto& writeEnd = written.sound.end;
                        // The old warning belongs to the new id until the settings on the list are on the disk.
                        std::erase_if(notSaved, [&](const NotSaved& one) { return isSamePreset(one.id, id); });
                        if (!writeEnd.saved)
                            notSaved.push_back({newId, writeEnd});
                        if (!writeEnd.saved && writeEnd.finished && !isFinishing)
                            ask(questions::soundNotSaved(toText(newId.name), writeEnd.error), {});
                        tellAboutFilesOf(writeEnd);
                        tell(written.news);
                        return;
                    }
                    if (find(id) == nullptr && list.rename(newId, id.name))
                        changes.sendChangeMessage();
                    else // Another sound has the old name by now, and will take its file.
                        rememberEnd(newId, end);
                    ask(questions::soundNotRenamed(toText(id.name), end.error), {});
                });
    return Done{};
}

Status OwnPresetsOnDisk::remove(const OwnPresetId& id)
{
    if (!isRead)
        return stillReading();
    const auto* found = find(id);
    const auto removed = found != nullptr ? *found : OwnPreset{};
    if (auto isGone = list.remove(id); !isGone)
        return isGone;
    changeFiles([this, id] { return files->remove(id); },
                [this, id, removed](const Status& isGone) {
                    if (isGone) {
                        std::erase_if(notSaved, [&](const NotSaved& one) { return isSamePreset(one.id, id); });
                        return;
                    }
                    if (find(removed.id()) == nullptr && list.save(removed))
                        changes.sendChangeMessage();
                    ask(questions::soundNotDeleted(toText(removed.sound.name), isGone.error()), {});
                });
    return Done{};
}

// Closing the app

void OwnPresetsOnDisk::finish(std::function<void(bool)> then)
{
    agreedToLose.clear();
    isFinishing = true;
    background.run([this] { return files->settle(); },
                   [this, then = std::move(then)](const std::vector<SaveEnd>& news) {
                       isFinishing = false;
                       tell(news);
                       const auto lost = onlyInList();
                       if (lost.empty())
                           return then(true);
                       const auto tryAgain = [this, then, lost] {
                           for (const auto& preset : lost)
                               write(preset);
                           finish(then);
                       };
                       const auto closeAnyway = [this, then, lost] {
                           agreedToLose = lost;
                           then(true);
                       };
                       juce::StringArray names;
                       for (const auto& preset : lost)
                           names.add(toText(preset.sound.name));
                       ask(questions::soundsWouldBeLost(names, notSaved.back().end.error),
                           {tryAgain, [then] { then(false); }, closeAnyway});
                   });
}

bool OwnPresetsOnDisk::areFinished() const
{
    return changesRunning == 0 &&
           std::ranges::equal(onlyInList(), agreedToLose, [](const OwnPreset& now, const OwnPreset& then) {
               return now.folder == then.folder && now.sound == then.sound;
           });
}

void OwnPresetsOnDisk::rememberEnd(const OwnPresetId& id, const SaveEnd& end)
{
    std::erase_if(notSaved, [&](const NotSaved& other) { return isSamePreset(other.id, id); });
    if (!end.saved)
        notSaved.push_back({id, end});
}

std::vector<OwnPreset> OwnPresetsOnDisk::onlyInList() const
{
    std::vector<OwnPreset> found;
    std::ranges::copy_if(all(), std::back_inserter(found), [this](const OwnPreset& own) {
        return std::ranges::any_of(notSaved, [&](const NotSaved& one) { return isSamePreset(one.id, own.id()); });
    });
    return found;
}

// What saving has left

void OwnPresetsOnDisk::timerCallback()
{
    if (!background.isRunning()) // A slow drive must not collect a queue of these.
        background.run([this] { return files->settle(); }, [this](const std::vector<SaveEnd>& news) { tell(news); });
}

void OwnPresetsOnDisk::tell(const std::vector<SaveEnd>& news)
{
    for (const auto& end : news) {
        if (end.saved)
            std::erase_if(notSaved, [&](const NotSaved& one) { return one.end.note == end.note; });
        if (end.finished && end.leftThere.empty())
            ask(questions::saveEndedLater(end), {});
        else
            tellAboutFilesOf(end);
    }
}

void OwnPresetsOnDisk::tellAboutFilesOf(const SaveEnd& end)
{
    const auto giveUp = [this, end] {
        background.run([this, end] { return files->giveUp(end); },
                       [this](const std::optional<SaveEnd>& left) {
                           if (left)
                               tellAboutFilesOf(*left);
                       });
    };
    const auto wereShown = [this, end] {
        background.run([this, end] { return files->filesWereShown(end), true; }, [](bool) {});
    };
    if (!end.finished) {
        ask(questions::trouble({.kind = KeeperTrouble::Kind::saveNotFinished, .error = end.error, .save = end}),
            {{}, giveUp});
    } else if (!end.leftThere.empty()) {
        ask(questions::filesLeft(end), {wereShown});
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
