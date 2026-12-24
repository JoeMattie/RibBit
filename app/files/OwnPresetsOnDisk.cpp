#include "OwnPresetsOnDisk.h"
#include "Paths.h"
#include "songfile/format/SoundText.h"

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

Error stillSaving()
{
    return {ErrorKind::refused, "The last save of this sound is not finished yet. The app tells you when it is. "
                                "Then you can try again."};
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
        Instrument asWritten;         // What the file with the new name holds, now or when its save has ended.
    };
    struct Removed {
        Status isGone;
        std::vector<SaveEnd> news;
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
        settleSaver(); // First, because a save that a crash cut short can still give a file its name.
        Found found;
        found.news = takeNews();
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
        settleSaver(); // An earlier save of this sound can end now, and then its file is the one to replace.
        const auto key = keyOf(preset.id());
        const auto number = startSave(key);
        const auto old = known.find(key);
        const auto* inPlaceOf = old == known.end() ? nullptr : &old->second;
        const auto wasLink = old != known.end() && isKnownThroughLink(old->second);
        auto saved = saveOwnSound(disk, saver, pathOf(preset.folder), preset.sound, rules, inPlaceOf);
        if (saved.end.saved) {
            behindList.erase(key);
            newestKnown[key] = number;
        } else {
            behindList.insert(key);
        }
        waitFor(saved.end, key, preset.sound, number, wasLink);
        return remember(preset.folder, std::move(saved));
    }

    Renamed rename(const OwnPresetId& id, const OwnPreset& renamed)
    {
        settleSaver();
        const auto oldKey = keyOf(id);
        const auto newKey = keyOf(renamed.id());
        lookAgainBeforeChange(oldKey);
        lookAgainBeforeChange(newKey);
        if (isStillSaving(oldKey) || isStillSaving(newKey)) {
            SavedSound refused{.end = {.trouble = SaveTrouble::other, .error = stillSaving()}};
            return {{std::move(refused), takeNews()}, std::nullopt, {}};
        }
        const auto old = known.find(oldKey);
        if (old == known.end()) // It could not be saved before.
            return {save(renamed), std::nullopt, renamed.sound};
        // The list has no other sound with this name, so this is from an earlier try that looked failed.
        if (const auto earlier = known.find(newKey);
            earlier != known.end() && earlier->second.file != old->second.file && removeOwnSound(disk, earlier->second))
            known.erase(earlier);
        const auto number = startSave(newKey);
        const auto wasLink = isKnownThroughLink(old->second);
        const auto writesOlderSettings = behindList.contains(oldKey);
        auto saved = renameOwnSound(disk, saver, pathOf(id.folder), old->second, renamed.sound.name, rules);
        Instrument asWritten = old->second.sound;
        asWritten.name = renamed.sound.name;
        if (saved.end.saved)
            newestKnown[newKey] = number;
        waitFor(saved.end, newKey, asWritten, number, wasLink, writesOlderSettings);
        if (!saved.end.saved)
            return {remember(id.folder, std::move(saved)), std::nullopt, std::move(asWritten)};
        known.erase(old);
        auto ended = remember(id.folder, std::move(saved));
        if (behindList.erase(oldKey) == 0)
            return {std::move(ended), std::nullopt, std::move(asWritten)};
        auto written = save(renamed);
        return {std::move(ended), std::move(written), std::move(asWritten)};
    }

    Removed remove(const OwnPresetId& id)
    {
        settleSaver();
        const auto key = keyOf(id);
        lookAgainBeforeChange(key);
        if (isStillSaving(key)) // Its file could come back after this, and the sound with it.
            return {stillSaving(), takeNews()};
        const auto old = known.find(key);
        if (old == known.end()) {
            behindList.erase(key);
            return {Done{}, takeNews()};
        }
        if (auto removed = removeOwnSound(disk, old->second); !removed)
            return {std::move(removed), takeNews()};
        // Nobody needs to hear any more that it is saved now.
        std::erase_if(news, [file = disk.resolved(old->second.file)](const SaveEnd& end) {
            return end.finished && end.leftThere.empty() && end.file == file;
        });
        known.erase(old);
        behindList.erase(key);
        return {Done{}, takeNews()};
    }

    std::vector<SaveEnd> settle()
    {
        settleSaver();
        return takeNews();
    }

    // For closing: only saves of this run get one more try. The next start tries the others again, and a slow drive
    // must not hold up the person for them.
    std::vector<SaveEnd> settleOwn()
    {
        if (std::ranges::any_of(waiting, [](const auto& one) { return one.second.number > 0 && !one.second.isSaved; }))
            settleSaver();
        return takeNews();
    }

    std::optional<SaveEnd> giveUp(const SaveEnd& save)
    {
        auto left = saver.giveUp(save);
        if (!left)
            return left;
        // The file can be there all the same, and then Delete and Rename have to find it.
        const auto found = waiting.find(left->note);
        if (found != waiting.end() && found->second.number > 0 && !left->saved && left->content)
            lookAfterGiveUp(found->second, *left);
        applyEnd(*left);
        return left;
    }
    void filesWereShown(const SaveEnd& save) { saver.filesWereShown(save); }

private:
    // A save that is not finished. One of an earlier run of the app has only the file.
    struct WaitingSave {
        std::filesystem::path file;
        bool isSaved = false; // Then only what is left of the old file still has to go.
        Key key;
        Instrument sound;
        std::uint64_t number = 0;
        bool wasLink = false; // Known through a link when the save started. Its file is not ours to remove.
        bool writesOlderSettings = false; // The list shows newer settings than this save writes.
    };

    struct AfterGiveUp {
        WaitingSave save;
        SaveEnd end;
    };

    bool isKnownThroughLink(const OwnSound& sound) const
    {
        return disk.resolved(sound.file) !=
               disk.resolved(sound.file.parent_path()) / sound.file.filename();
    }

    std::uint64_t startSave(const Key& key)
    {
        const auto number = ++nextSaveNumber;
        newestStarted[key] = number;
        return number;
    }

    void waitFor(const SaveEnd& end, const Key& key, const Instrument& sound, std::uint64_t number, bool wasLink,
                 bool writesOlderSettings = false)
    {
        if (!end.finished && !end.note.empty())
            waiting.insert_or_assign(
                end.note, WaitingSave{end.file, end.saved, key, sound, number, wasLink, writesOlderSettings});
    }

    // Whether nobody knows yet what the file of this sound will hold.
    bool isStillSaving(const Key& key) const
    {
        const auto now = known.find(key);
        const auto file = now == known.end() ? std::filesystem::path{} : disk.resolved(now->second.file);
        return std::ranges::any_of(waiting, [&](const auto& one) {
            const auto& save = one.second;
            return !save.isSaved && (save.number > 0 ? save.key == key : !file.empty() && save.file == file);
        });
    }

    void lookAfterGiveUp(const WaitingSave& save, const SaveEnd& end)
    {
        Checksum content;
        const auto result = disk.checksum(end.file, content);
        if (result != DiskResult::done) {
            if (result == DiskResult::missing)
                afterGiveUp.erase(save.key);
            else
                afterGiveUp.insert_or_assign(save.key, AfterGiveUp{save, end});
            return;
        }
        afterGiveUp.erase(save.key);
        if (!end.content || content != *end.content)
            return;
        const auto knownNumber = newestKnown.find(save.key);
        if (knownNumber != newestKnown.end() && save.number <= knownNumber->second)
            return;
        known.insert_or_assign(save.key, soundOf(save, end));
        newestKnown[save.key] = save.number;
    }

    void lookAgainBeforeChange(const Key& key)
    {
        const auto found = afterGiveUp.find(key);
        if (found == afterGiveUp.end())
            return;
        const auto pending = found->second;
        lookAfterGiveUp(pending.save, pending.end);
    }

    // What the person should hear about earlier saves is collected until the next answer.
    void settleSaver()
    {
        for (auto& end : saver.settle()) {
            applyEnd(end);
            news.push_back(std::move(end));
        }
    }

    std::vector<SaveEnd> takeNews() { return std::exchange(news, {}); }

    void applyEnd(const SaveEnd& end)
    {
        const auto found = waiting.find(end.note);
        if (found == waiting.end()) {
            if (!end.finished)
                waiting.emplace(end.note, WaitingSave{.file = end.file, .isSaved = end.saved});
            return;
        }
        auto& save = found->second;
        const auto isFromEarlierRun = save.number == 0;
        if (end.saved && end.content && save.number > 0)
            hasBeenSaved(save, end);
        save.isSaved = end.saved;
        if (end.finished) {
            const auto file = end.file.empty() ? save.file : end.file;
            waiting.erase(found);
            if (isFromEarlierRun && !file.empty())
                refreshFolder(file.parent_path());
        }
    }

    void hasBeenSaved(const WaitingSave& save, const SaveEnd& end)
    {
        const auto newest = newestKnown.find(save.key);
        if (newest == newestKnown.end() || save.number > newest->second) {
            known.insert_or_assign(save.key, soundOf(save, end));
            newestKnown[save.key] = save.number;
        } else if (const auto now = known.find(save.key);
                   !save.wasLink && save.number < newest->second && now != known.end()) {
            // The newer save had to take another file, so this one would be a second sound after the next start.
            if (!disk.isSameFile(now->second.file, end.file).value_or(true))
                static_cast<void>(disk.removeOurs(end.file, *end.content));
        }
        if (newestStarted[save.key] == save.number && !save.writesOlderSettings)
            behindList.erase(save.key);
    }

    OwnSound soundOf(const WaitingSave& save, const SaveEnd& end) const
    {
        // The sound can be known by a link to this file. Delete and Rename have to see that link.
        const auto now = known.find(save.key);
        const auto isSameFile = now != known.end() && disk.resolved(now->second.file) == end.file;
        return {finishedSound(save.sound, rules), {}, isSameFile ? now->second.file : end.file, *end.content};
    }

    std::string folderOf(const std::filesystem::path& folder) const
    {
        const auto resolved = disk.resolved(folder);
        return resolved == disk.resolved(allSounds) ? std::string{} : textOf(resolved.filename());
    }

    void refreshFolder(const std::filesystem::path& folder)
    {
        const auto name = folderOf(folder);
        Found found;
        if (!read(name, found))
            return;
        std::set<Key> onDisk;
        for (const auto& preset : found.sounds)
            onDisk.insert(keyOf(preset.id()));
        for (auto it = known.begin(); it != known.end();) {
            const bool isWaiting = std::ranges::any_of(waiting, [&](const auto& one) {
                return one.second.number > 0 && one.second.key == it->first;
            });
            if (it->first.first == name && !onDisk.contains(it->first) && !behindList.contains(it->first) &&
                !afterGiveUp.contains(it->first) && !isWaiting)
                it = known.erase(it);
            else
                ++it;
        }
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
        if (saved.end.finished) // Or else it is told first, and tried again later.
            settleSaver();
        return {std::move(saved), takeNews()};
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
    std::map<Key, AfterGiveUp> afterGiveUp;
    std::vector<SaveEnd> news;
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
                    if (find(id) == nullptr && list.rename(newId, id.name)) {
                        if (!end.finished)
                            lateRenames.insert_or_assign(end.note, OwnPreset{result.asWritten, id.folder});
                        changes.sendChangeMessage();
                    } else { // Another sound has the old name by now, and will take its file.
                        const auto keepsWarning =
                            isSamePreset(id, newId) &&
                            std::ranges::any_of(notSaved, [&](const NotSaved& one) { return isSamePreset(one.id, id); });
                        if (!keepsWarning)
                            rememberEnd(newId, end);
                    }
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
                [this, id, removed](const auto& result) {
                    const auto& isGone = result.isGone;
                    tell(result.news);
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
    background.run([this] { return files->settleOwn(); },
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
        showLateRename(end);
        if (end.finished && end.leftThere.empty())
            ask(questions::saveEndedLater(end), {});
        else
            tellAboutFilesOf(end);
    }
}

// The list has gone back to the old name, and now there is a file with the new one too.
void OwnPresetsOnDisk::showLateRename(const SaveEnd& end)
{
    const auto late = lateRenames.find(end.note);
    if (late == lateRenames.end() || (!end.saved && !end.finished))
        return;
    if (end.saved && find(late->second.id()) == nullptr && list.save(late->second))
        changes.sendChangeMessage();
    lateRenames.erase(late);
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
