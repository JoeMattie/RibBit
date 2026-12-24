#include "OwnPresetsOnDisk.h"
#include "Paths.h"
#include "songfile/format/SoundText.h"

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
    std::vector<SaveEnd> news;                  // About earlier tries and other files.
    std::optional<std::string> nameInFile = {}; // After a rename: of the sound with the old name, if it still has one.
};

// What is on the disk, and every step that touches it.
class OwnPresetsOnDisk::Files {
public:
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
        lookAfterGiveUp(key);
        const auto old = known.find(key);
        const auto* inPlaceOf = old == known.end() ? nullptr : &old->second;
        const auto number = ++newestSave;
        auto saved = saveOwnSound(disk, saver, pathOf(preset.folder), preset.sound, rules, inPlaceOf);
        return remember(preset, std::move(saved), number);
    }

    Saved rename(const OwnPresetId& id, const OwnPreset& renamed)
    {
        settleSaver();
        const auto oldKey = keyOf(id);
        const auto newKey = keyOf(renamed.id());
        lookAfterGiveUp(oldKey);
        lookAfterGiveUp(newKey);
        if (isStillSaving(oldKey) || isStillSaving(newKey))
            return {{.end = {.trouble = SaveTrouble::other, .error = stillSaving()}}, takeNews()};
        const auto old = known.find(oldKey);
        if (old == known.end()) // It could not be saved before.
            return save(renamed);
        // The list has no other sound with this name, so this is from an earlier try that looked failed.
        if (const auto earlier = known.find(newKey);
            earlier != known.end() && earlier->second.file != old->second.file && removeOwnSound(disk, earlier->second))
            known.erase(earlier);
        auto sound = old->second;
        sound.sound = renamed.sound; // When its last save has failed, the list shows something newer than the file.
        const auto number = ++newestSave;
        auto saved = renameOwnSound(disk, saver, pathOf(id.folder), sound, renamed.sound.name, rules);
        if (saved.end.saved)
            known.erase(old);
        return remember(renamed, std::move(saved), number);
    }

    // It can have other capitals than the name in the list.
    std::optional<std::string> nameInFile(const OwnPresetId& id) const
    {
        const auto now = known.find(keyOf(id));
        return now == known.end() ? std::nullopt : std::optional{now->second.sound.name};
    }

    Removed remove(const OwnPresetId& id)
    {
        settleSaver();
        const auto key = keyOf(id);
        lookAfterGiveUp(key);
        if (isStillSaving(key)) // Its file could come back after this, and the sound with it.
            return {stillSaving(), takeNews()};
        const auto old = known.find(key);
        if (old == known.end())
            return {Done{}, takeNews()};
        if (auto removed = removeOwnSound(disk, old->second); !removed)
            return {std::move(removed), takeNews()};
        // Nobody needs to hear any more that it is saved now.
        std::erase_if(news, [file = disk.resolved(old->second.file)](const SaveEnd& end) {
            return end.finished && end.leftThere.empty() && end.file == file;
        });
        known.erase(old);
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
        if (std::ranges::any_of(waiting, [](const auto& one) { return one.second.number > 0 && one.second.isOpen(); }))
            settleSaver();
        return takeNews();
    }

    std::optional<SaveEnd> giveUp(const SaveEnd& save)
    {
        auto left = saver.giveUp(save);
        if (!left)
            return left;
        const auto found = waiting.find(left->note);
        if (found != waiting.end() && found->second.number > 0 && !left->saved && left->content)
            found->second.end = *left; // The file can be there all the same, see lookAfterGiveUp().
        else
            applyEnd(*left);
        return left;
    }
    void filesWereShown(const SaveEnd& save) { saver.filesWereShown(save); }

private:
    // A save that is not finished, or that the person gave up. One of an earlier run of the app has only the end.
    struct WaitingSave {
        SaveEnd end;
        Key key;
        Instrument sound;
        std::uint64_t number = 0; // From 1 for the saves of this run.

        // Once it is saved, only what is left of the old file still has to go. After Give up nobody goes on with it.
        bool isOpen() const { return !end.saved && !end.finished; }
    };

    // Whether nobody knows yet what the file of this sound will hold.
    bool isStillSaving(const Key& key) const
    {
        const auto now = known.find(key);
        const auto file = now == known.end() ? std::filesystem::path{} : disk.resolved(now->second.file);
        return std::ranges::any_of(waiting, [&](const auto& one) {
            const auto& save = one.second;
            return save.isOpen() && (save.number > 0 ? save.key == key : !file.empty() && save.end.file == file);
        });
    }

    // The file of a save that the person gave up can be there or not. So look before each change of the sound, until
    // the drive has answered once.
    void lookAfterGiveUp(const Key& key)
    {
        std::erase_if(waiting, [&](const auto& one) {
            const auto& save = one.second;
            if (save.key != key || !save.end.finished)
                return false;
            Checksum content;
            const auto result = disk.checksum(save.end.file, content);
            if (result == DiskResult::done && content == save.end.content)
                hasBeenSaved(save);
            const auto hasAnswered = result == DiskResult::done || result == DiskResult::missing;
            if (!hasAnswered)
                known.try_emplace(key, soundOf(save)); // Or else Delete would do nothing and say that it is gone.
            return hasAnswered;
        });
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
                waiting.emplace(end.note, WaitingSave{.end = end});
            return;
        }
        auto& save = found->second;
        save.end = end;
        if (save.number == 0 && end.finished && !end.saved)
            findPutBack(end.file);
        if (save.number > 0 && end.saved && end.content)
            hasBeenSaved(save);
        if (end.finished)
            waiting.erase(found);
    }

    void hasBeenSaved(const WaitingSave& save)
    {
        // When a newer save had to take another file, both files stay. Only the person deletes a sound.
        if (const auto newest = newestKnown.find(save.key);
            newest != newestKnown.end() && save.number <= newest->second)
            return;
        known.insert_or_assign(save.key, soundOf(save));
        newestKnown[save.key] = save.number;
    }

    OwnSound soundOf(const WaitingSave& save) const
    {
        // The sound can be known by a link to this file. Delete and Rename have to see that link.
        const auto now = known.find(save.key);
        const auto isSameFile = now != known.end() && disk.resolved(now->second.file) == save.end.file;
        return {finishedSound(save.sound, rules), {}, isSameFile ? now->second.file : save.end.file, *save.end.content};
    }

    // A save of the last run had put the old file aside, and now it has its name back. When the sounds were read in
    // between, the sound is known by the file that is gone.
    void findPutBack(const std::filesystem::path& file)
    {
        const auto content = contentNow(disk, file);
        const auto found = std::ranges::find_if(known, [&](const auto& one) {
            const auto& own = one.second;
            return own.content == content && disk.resolved(own.file.parent_path()) == file.parent_path() &&
                   disk.look(own.file) == iconsequence::Found::nothing;
        });
        if (found != known.end())
            found->second.file = file;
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

    Saved remember(const OwnPreset& preset, SavedSound saved, std::uint64_t number)
    {
        const auto key = keyOf(preset.id());
        if (saved.sound) {
            known.insert_or_assign(key, *saved.sound);
            newestKnown[key] = number;
        }
        if (saved.end.finished) // Or else it is told first, and tried again later.
            settleSaver();
        else if (!saved.end.note.empty())
            waiting.insert_or_assign(saved.end.note, WaitingSave{saved.end, key, preset.sound, number});
        return {std::move(saved), takeNews()};
    }

    Disk& disk;
    const std::filesystem::path allSounds;
    const SoundRules rules;
    FileSaver saver;
    std::map<Key, OwnSound> known;
    std::map<std::filesystem::path, WaitingSave> waiting; // By the note of the SaveEnd.
    std::uint64_t newestSave = 0;
    std::map<Key, std::uint64_t> newestKnown; // The save that `known` is from.
    std::vector<SaveEnd> news;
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
                    if (end.saved)
                        showCapitals(id);
                });
}

Status OwnPresetsOnDisk::rename(const OwnPresetId& id, const std::string& newName)
{
    if (!isRead)
        return stillReading();
    if (auto renamed = list.rename(id, newName); !renamed)
        return renamed;
    const auto renamed = *find({newName, id.folder});
    const auto onlyCapitals = isSamePreset(id, renamed.id());
    const auto work = [this, id, renamed] {
        auto saved = files->rename(id, renamed);
        saved.nameInFile = files->nameInFile(id);
        return saved;
    };
    changeFiles(work, [this, id, renamed, onlyCapitals](const Saved& saved) {
        const auto& end = saved.sound.end;
        if (saved.sound.oldOneStays)
            ask(questions::oldSoundStays(toText(id.name), toText(renamed.sound.name)), {});
        tellAboutFilesOf(end);
        tell(saved.news);
        if (end.saved) {
            rememberEnd(id, end);
            return showCapitals(renamed.id());
        }
        if ((onlyCapitals || find(id) == nullptr) && list.rename(renamed.id(), saved.nameInFile.value_or(id.name))) {
            if (!end.finished) {
                lateRenames.insert_or_assign(end.note, LateRename{renamed, onlyCapitals});
                if (onlyCapitals && isNotSaved(id)) // Its new settings are saved when the rename is.
                    rememberEnd(id, end);
            }
            changes.sendChangeMessage();
        } else // Another sound has the old name by now, and will take its file.
            rememberEnd(renamed.id(), end);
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

bool OwnPresetsOnDisk::isNotSaved(const OwnPresetId& id) const
{
    return std::ranges::any_of(notSaved, [&](const NotSaved& one) { return isSamePreset(one.id, id); });
}

std::vector<OwnPreset> OwnPresetsOnDisk::onlyInList() const
{
    std::vector<OwnPreset> found;
    std::ranges::copy_if(all(), std::back_inserter(found),
                         [this](const OwnPreset& own) { return isNotSaved(own.id()); });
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

// After a refused rename the list can have other capitals than the change that came next.
void OwnPresetsOnDisk::showCapitals(const OwnPresetId& inFile)
{
    const auto* own = find(inFile);
    if (own != nullptr && own->sound.name != inFile.name && list.rename(inFile, inFile.name))
        changes.sendChangeMessage();
}

// The list has gone back to the old name, and now there is a file with the new one too.
void OwnPresetsOnDisk::showLateRename(const SaveEnd& end)
{
    const auto late = lateRenames.find(end.note);
    if (late == lateRenames.end() || (!end.saved && !end.finished))
        return;
    const auto& [renamed, onlyCapitals] = late->second;
    if (end.saved && onlyCapitals)
        showCapitals(renamed.id());
    else if (end.saved && find(renamed.id()) == nullptr && list.save(renamed))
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
