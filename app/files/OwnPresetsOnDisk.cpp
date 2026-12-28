#include "OwnPresetsOnDisk.h"
#include "Paths.h"
#include "SavedPlaces.h"
#include "songfile/format/SoundText.h"
#include "songfile/storage/Places.h"

namespace iconsequence {

namespace {
const juce::String toldSoundsSetting = "files.toldSounds";
const juce::String toldChosenSoundsSetting = "files.toldChosenSounds"; // About those in the chosen folder.
const juce::String olderToldSoundsSetting = "files.unreadableSounds";
const juce::String hasOpenedAgain = "\t"; // At the end of such a line.

Error stillReading()
{
    return {ErrorKind::refused, "Your own sounds are still being read. Try again in a moment."};
}

Error stillSaving()
{
    return {ErrorKind::refused, "The last save of this sound is not finished yet. The app tells you when it is. "
                                "Then you can try again."};
}

Error changedSinceAsked(bool isThere)
{
    const std::string why = "It has changed since the app asked.";
    return {ErrorKind::refused, isThere ? why + " The file is still there." : why};
}

Error changedSinceRead()
{
    return {ErrorKind::refused, "This file has been changed since you opened or saved it."};
}

// These are for the page, which opens Save as then.
Error itsFileIs(DiskResult result)
{
    if (result == DiskResult::missing)
        return {ErrorKind::fileMissing, "The file of this sound is gone."};
    if (result == DiskResult::unreachable)
        return cannotSave(result);
    return {ErrorKind::cannotRead, "The file of this sound cannot be read."};
}

Error itsFileStaysAsItIs(const ReadReport& report)
{
    return {ErrorKind::refused,
            report.newer ? "This sound is from a newer version." : "The file of this sound was damaged."};
}

Error itsFileHasChanged()
{
    return {ErrorKind::refused, "Something else has changed the file of this sound."};
}

Error nameIsTaken()
{
    return {ErrorKind::refused, "This folder already has a sound with this name."};
}

Error nameIsStillInUse()
{
    return {ErrorKind::refused, "This name is still in use while an earlier change is being saved. "
                                "Try again in a moment, or choose another name."};
}

// Somebody can have made a folder called Custom 1 by hand. The list shows its sounds with those that lie in no folder.
std::string nameInList(const std::string& folder)
{
    return isSameName(folder, shownFolderName({}).toStdString()) ? std::string{} : folder;
}

// "Band/Horn.bit" for a sound in a folder of its own.
juce::String nameInFolder(const std::string& folder, const std::filesystem::path& file)
{
    const auto name = fileOf(file).getFileName();
    return folder.empty() ? name : toText(folder) + "/" + name;
}

// Why a sound or a folder with sounds cannot be opened.
juce::String lineAbout(const juce::String& name, const Error& error)
{
    return name + ": " + toText(error.message).replaceCharacter('\n', ' ');
}
} // namespace

struct OwnPresetsOnDisk::Unreadable {
    juce::String name; // Of a sound, or of a folder with sounds. No two are the same: each is told once.
    Error error;
};

struct OwnPresetsOnDisk::Opened {
    juce::StringArray opened; // The names of sounds and folders, as in Unreadable.
    std::vector<Unreadable> unreadable;
};

struct OwnPresetsOnDisk::Found : Opened {
    std::vector<std::string> folders;
    std::vector<OwnPreset> sounds;
    std::vector<SaveEnd> news;
    std::optional<Error> error;
};

struct OwnPresetsOnDisk::Saved {
    SavedSound sound;
    std::vector<SaveEnd> news; // About earlier tries and other files.
    std::string name = {};     // What the sound is called now.
    bool newNameWasTaken = false;
    OwnPresetNumber lateOne = 0;              // After a rename: the sound that has the new name when it ends late.
    std::optional<DeletedFile> oldFile = {};  // After a rename: the one that it had until then.
    std::optional<OwnPreset> earlierTry = {}; // After a rename that failed: the file of an earlier one is there.
};

struct OwnPresetsOnDisk::SavedIfKnown {
    std::optional<Error> refused; // Then nothing was written.
    Saved saved;
    std::optional<OwnPreset> before; // What was in its file. The list can show an earlier try by then.
};

struct OwnPresetsOnDisk::LookedAgain {
    std::vector<SaveEnd> news;
    bool canStillEnd = false; // Or else the drive has answered.
};

struct OwnPresetsOnDisk::KnownSound {
    OwnSound sound;
    std::string folder;
    HomeThen home;                          // Where it was when the app read or wrote it.
    std::optional<HomeThen> toldAbout = {}; // Another one that was in its place, and the person has heard that.
};

struct OwnPresetsOnDisk::NewOnDisk : Opened {
    std::vector<std::string> folders;
    std::vector<KnownSound> sounds;
};

// What is on the disk, and every step that touches it.
//
// It knows a sound by its number. The list can give a name to another sound before the drive has let go of it.
class OwnPresetsOnDisk::Files {
public:
    struct Removed {
        Status isGone;
        std::vector<SaveEnd> news;
        std::string name = {};                // Of a sound that is still there.
        std::optional<DeletedFile> file = {}; // That it had, and that is gone now.
    };

    Files(Disk& usedDisk, const AppFolders& folders, SoundRules soundRules)
        : disk(usedDisk),
          usual(placesOf(folders)),
          places(usual),
          hasHome(folders.home != juce::File{}),
          rules(std::move(soundRules)),
          saver(disk, pathTo(folders.saves), pathTo(folders.home)),
          savedPlaces(disk, folders)
    {
    }

    Found read()
    {
        settleSaver(); // First, because a save that a crash cut short can still give a file its name.
        Found found;
        found.news = takeNews();
        for (const auto& place : differentPlaces())
            read(place, found);
        return found;
    }

    // Sounds that have come since then. The next start tells about those that cannot be read.
    NewOnDisk findNew()
    {
        NewOnDisk found;
        for (const auto& place : differentPlaces()) {
            auto inside = foldersInside(place);
            inside.insert(inside.begin(), std::string{});
            for (const auto& folder : inside) {
                auto read = readOwnSounds(disk, pathOf(place, folder), rules);
                if (!read)
                    continue;
                found.folders.push_back(nameInList(folder));
                addNew(std::move(read).value().sounds, place, folder, found);
            }
        }
        return found;
    }

    // New sounds and folders go there from now on, or into the usual folder when it is empty. Those that were read or
    // written elsewhere stay where they are, and the list keeps them. Returns what is in the chosen folder.
    NewOnDisk useFolder(const std::filesystem::path& folder)
    {
        NewOnDisk found;
        chosen = folder;
        if (chosen.empty())
            return found;
        if (std::ranges::find(places, chosen) == places.end())
            places.push_back(chosen);
        readChosen({}, found);
        for (const auto& name : foldersInside(chosen))
            readChosen(name, found);
        return found;
    }

    // Whether something new went to the usual folder since the last call, because the chosen one was gone.
    bool hasMissedChosenFolder() { return std::exchange(missedChosen, false); }

    // The list has given them numbers.
    void add(const std::map<OwnPresetNumber, KnownSound>& sounds)
    {
        for (const auto& [number, sound] : sounds) {
            known.insert_or_assign(number, sound);
            withoutNumber.erase(sound.sound.file);
        }
    }

    Status makeFolder(const std::string& name) { return makeSoundFolder(disk, pathOf(placeForNew(), name)); }

    // Goes into the file of this sound and of no other. Without one, it gets a new file and a name that is free.
    Saved save(OwnPreset preset)
    {
        settleSaver(); // An earlier save of this sound can end now, and then its file is the one to replace.
        lookAfterGiveUp(preset.number);
        const auto isNew = !nameOf(preset.number);
        const auto wanted = std::exchange(preset.sound.name, freeName(preset));
        const auto old = known.find(preset.number);
        if (old != known.end())
            if (auto why = whyNotInItsHome(old->second, changedSinceRead()))
                return {{.end = {.trouble = SaveTrouble::other, .error = std::move(*why)}},
                        takeNews(),
                        old->second.sound.sound.name};
        const auto* inPlaceOf = old == known.end() ? nullptr : &old->second.sound;
        const auto folder = inPlaceOf == nullptr ? pathOf(placeForNew(), preset.folder) : folderOf(old->second);
        const auto number = ++newestSave;
        auto saved = saveOwnSound(disk, saver, folder, preset.sound, rules, inPlaceOf);
        auto result = remember(preset, std::move(saved), number);
        result.newNameWasTaken = isNew && wanted != preset.sound.name;
        return result;
    }

    // The same, but only when no file can be lost that the person does not know.
    SavedIfKnown saveIfKnown(OwnPreset preset)
    {
        settleSaver();
        lookAfterGiveUp(preset.number);
        std::optional<OwnPreset> before;
        if (const auto old = known.find(preset.number); old != known.end()) {
            const auto& own = old->second;
            before = OwnPreset{own.sound.sound, own.folder, own.sound.report, preset.number};
            if (auto why = whyNotKnown(old->second))
                return {std::move(why), {{}, takeNews()}, std::move(before)};
        }
        return {std::nullopt, save(std::move(preset)), std::move(before)};
    }

    // When it ends late, a new file belongs to `lateOne`, and the file that the sound had still to the sound itself.
    Saved rename(const OwnPreset& renamed, const std::string& oldName, OwnPresetNumber lateOne)
    {
        settleSaver();
        lookAfterGiveUp(renamed.number);
        lookAfterGiveUp(lateOne);
        const auto nameNow = [&] { // It goes back to the old name when the disk has no file of it.
            auto old = renamed;
            old.sound.name = oldName;
            return nameOf(renamed.number).value_or(freeName(old));
        };
        const auto earlierTry = [&]() -> std::optional<OwnPreset> {
            const auto found = lateOne == renamed.number ? known.end() : known.find(lateOne);
            if (found == known.end())
                return std::nullopt;
            return OwnPreset{found->second.sound.sound, found->second.folder, found->second.sound.report, lateOne};
        };
        const auto refused = [&](Error why) {
            Saved saved{{.end = {.trouble = SaveTrouble::other, .error = std::move(why)}}, takeNews()};
            saved.name = nameNow();
            saved.earlierTry = earlierTry();
            return saved;
        };
        if (isStillSaving(renamed.number) || isStillSaving(lateOne))
            return refused(stillSaving());
        if (isTaken(renamed.sound.name, renamed, lateOne))
            return refused(nameIsTaken());

        const auto old = known.find(renamed.number);
        if (old != known.end())
            if (auto why = whyNotInItsHome(old->second, changedSinceRead()))
                return refused(std::move(*why));
        const auto earlier = lateOne == renamed.number ? known.end() : known.find(lateOne);
        const auto* inPlaceOf =
            earlier == known.end() || !isInSameHome(earlier->second) ? nullptr : &earlier->second.sound;
        const auto folder = old == known.end() ? pathOf(placeForNew(), renamed.folder) : folderOf(old->second);
        const auto oldFile = old == known.end() ? std::filesystem::path{} : disk.resolved(old->second.sound.file);
        const auto oldContent = old == known.end() ? Checksum{} : old->second.sound.content;
        const auto number = ++newestSave;
        SavedSound saved;
        if (old == known.end()) { // It could not be saved before.
            saved = saveOwnSound(disk, saver, folder, renamed.sound, rules, inPlaceOf);
        } else {
            auto sound = old->second.sound;
            sound.sound = renamed.sound; // When its last save has failed, the list shows something newer than the file.
            saved = renameOwnSound(disk, saver, folder, sound, renamed.sound.name, rules, inPlaceOf);
        }
        if (saved.end.saved && earlier != known.end())
            known.erase(earlier); // When something else is in its file now, that shows as a new sound.
        if (saved.end.saved && saved.end.note.empty())
            saved.end.home = homeNow(disk, homeOf(saved.end.file), saved.end.file);
        auto written = renamed;
        if (!saved.end.saved && (oldFile.empty() || saved.end.file != oldFile))
            written.number = lateOne;
        const auto oldOneIsGone = saved.end.saved && !saved.oldOneStays;
        auto result = remember(written, std::move(saved), number);
        if (oldOneIsGone)
            result.oldFile = DeletedFile{oldFile, oldContent, homeNow(disk, homeOf(oldFile), oldFile)};
        result.name = nameNow();
        result.lateOne = written.number;
        if (!result.sound.end.saved)
            result.earlierTry = earlierTry();
        return result;
    }

    Removed remove(OwnPresetNumber sound)
    {
        settleSaver();
        lookAfterGiveUp(sound);
        if (isStillSaving(sound)) // Its file could come back after this, and the sound with it.
            return {stillSaving(), takeNews(), nameOf(sound).value_or(std::string{})};
        const auto old = known.find(sound);
        if (old == known.end())
            return {Done{}, takeNews()};
        const auto& own = old->second.sound;
        const auto home = homeNow(disk, homeOf(own.file), own.file);
        if (auto why =
                whyNotInItsHome(old->second, changedSinceAsked(disk.look(own.file) == iconsequence::Found::file)))
            return {std::move(*why), takeNews(), own.sound.name};
        if (auto removed = removeOwnSound(disk, own); !removed)
            return {std::move(removed), takeNews(), own.sound.name};
        // Nobody needs to hear any more that it is saved now.
        std::erase_if(news, [file = disk.resolved(old->second.sound.file)](const SaveEnd& end) {
            return end.finished && end.leftThere.empty() && end.file == file;
        });
        DeletedFile removed{old->second.sound.file, old->second.sound.content, home};
        known.erase(old);
        return {Done{}, takeNews(), {}, std::move(removed)};
    }

    // For a name that a save may have given to its file, also after the person gave that save up.
    LookedAgain lookAgain(OwnPresetNumber sound)
    {
        settleSaver();
        for (auto& end : lookAfterGiveUp(sound)) {
            end.saved = true;
            end.leftThere.clear(); // The person knows about those.
            news.push_back(std::move(end));
        }
        const auto canStillEnd = std::ranges::any_of(
            waiting, [&](const auto& one) { return one.second.number > 0 && one.second.preset.number == sound; });
        return {takeNews(), canStillEnd};
    }

    std::vector<SaveEnd> settle()
    {
        savedPlaces.tryWhenDue();
        settleSaver();
        return takeNews();
    }

    // For closing: only saves of this run get one more try. The next start tries the others again, and a slow drive
    // must not hold up the person for them.
    std::vector<SaveEnd> settleOwn()
    {
        savedPlaces.tryNow();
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
        OwnPreset preset;
        std::uint64_t number = 0; // Of the save, not of the sound. From 1 for the saves of this run.

        // Once it is saved, only what is left of the old file still has to go. After Give up nobody goes on with it.
        bool isOpen() const { return !end.saved && !end.finished; }
    };

    // What the disk calls this sound, or will call it when its save ends well.
    std::optional<std::string> nameOf(OwnPresetNumber sound) const
    {
        if (const auto now = known.find(sound); now != known.end())
            return now->second.sound.sound.name;
        const auto save = std::ranges::find_if(
            waiting, [&](const auto& one) { return one.second.number > 0 && one.second.preset.number == sound; });
        return save == waiting.end() ? std::nullopt : std::optional{save->second.preset.sound.name};
    }

    // Whether the disk has another sound with this name, or may have one when a save ends. `lateOne` does not count.
    bool isTaken(const std::string& name, const OwnPreset& preset, OwnPresetNumber lateOne = 0) const
    {
        const auto hasIt = [&](OwnPresetNumber number, const OwnPresetId& id) {
            return number != preset.number && number != lateOne && isSamePreset(id, {name, preset.folder});
        };
        return std::ranges::any_of(known,
                                   [&](const auto& one) {
                                       return hasIt(one.first, {one.second.sound.sound.name, one.second.folder});
                                   }) ||
               std::ranges::any_of(waiting, [&](const auto& one) {
                   return one.second.number > 0 && hasIt(one.second.preset.number, one.second.preset.id());
               });
    }

    // The name that this sound should get. When that is taken, it keeps the one it has, and a new sound gets a number.
    std::string freeName(const OwnPreset& preset) const
    {
        const auto& name = preset.sound.name;
        if (!isTaken(name, preset))
            return name;
        if (const auto now = nameOf(preset.number))
            return *now;
        return nextFreeName(toText(name),
                            [&](const juce::String& other) { return isTaken(other.toStdString(), preset); })
            .toStdString();
    }

    // Whether nobody knows yet what the file of this sound will hold.
    bool isStillSaving(OwnPresetNumber sound) const
    {
        const auto now = known.find(sound);
        const auto file = now == known.end() ? std::filesystem::path{} : disk.resolved(now->second.sound.file);
        return std::ranges::any_of(waiting, [&](const auto& one) {
            const auto& save = one.second;
            return save.isOpen() &&
                   (save.number > 0 ? save.preset.number == sound : !file.empty() && save.end.file == file);
        });
    }

    // The file of a save that the person gave up can be there or not. So look before each change of the sound, until
    // the drive has answered once. Returns the saves whose file is there.
    std::vector<SaveEnd> lookAfterGiveUp(OwnPresetNumber sound)
    {
        std::vector<SaveEnd> worked;
        std::erase_if(waiting, [&](const auto& one) {
            const auto& save = one.second;
            if (save.number == 0 || save.preset.number != sound || !save.end.finished)
                return false;
            Checksum content;
            const auto result = disk.checksum(save.end.file, content);
            if (result == DiskResult::done && content == save.end.content) {
                hasBeenSaved(save);
                worked.push_back(save.end);
            }
            const auto hasAnswered = result == DiskResult::done || result == DiskResult::missing;
            if (!hasAnswered)
                known.try_emplace(
                    sound, knownAs(soundOf(save),
                                   save.preset.folder)); // Or else Delete would do nothing and say that it is gone.
            else if (result == DiskResult::missing)
                forget(sound, save.end); // Or else its name would stay taken.
            return hasAnswered;
        });
        return worked;
    }

    // The file that this save should have written is not there.
    void forget(OwnPresetNumber sound, const SaveEnd& save)
    {
        const auto now = known.find(sound);
        if (now != known.end() && now->second.sound.content == save.content &&
            disk.resolved(now->second.sound.file) == save.file)
            known.erase(now);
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
        const auto sound = save.preset.number;
        if (const auto newest = newestKnown.find(sound); newest != newestKnown.end() && save.number <= newest->second)
            return;
        known.insert_or_assign(sound, knownAs(soundOf(save), save.preset.folder));
        newestKnown[sound] = save.number;
    }

    OwnSound soundOf(const WaitingSave& save) const
    {
        // The sound can be known by a link to this file. Delete and Rename have to see that link.
        const auto now = known.find(save.preset.number);
        const auto isSameFile = now != known.end() && disk.resolved(now->second.sound.file) == save.end.file;
        return {finishedSound(save.preset.sound, rules),
                {},
                isSameFile ? now->second.sound.file : save.end.file,
                *save.end.content};
    }

    // A save of the last run had put the old file aside, and now it has its name back. When the sounds were read in
    // between, the sound is known by the file that is gone.
    void findPutBack(const std::filesystem::path& file)
    {
        const auto content = contentNow(disk, file);
        const auto found = std::ranges::find_if(known, [&](const auto& one) {
            const auto& own = one.second.sound;
            return own.content == content && disk.resolved(own.file.parent_path()) == file.parent_path() &&
                   disk.look(own.file) == iconsequence::Found::nothing;
        });
        if (found != known.end())
            found->second.sound.file = file;
    }

    // New sounds go into the last one, unless the person has chosen another folder.
    static std::vector<std::filesystem::path> placesOf(const AppFolders& folders)
    {
        std::vector<std::filesystem::path> all{pathTo(folders.sounds)};
        if (!folders.homeTakesFiles)
            all.push_back(pathTo(folders.homeInDocuments.getChildFile(folders.sounds.getFileName())));
        return all;
    }

    // The app can lie in its folder in Documents. Then both places are one folder, perhaps with two names.
    std::vector<std::filesystem::path> differentPlaces()
    {
        const auto& first = usual.front();
        return isOneFolder(disk, first, usual.back()) ? std::vector{first} : usual;
    }

    // Nothing here ever makes the chosen folder. Else sounds would land in a new and empty one while the real one is on
    // a stick in a drawer.
    std::filesystem::path placeForNew()
    {
        if (!chosen.empty() && disk.look(chosen) != iconsequence::Found::folder) {
            chosen.clear();
            missedChosen = true;
        }
        return chosen.empty() ? usual.back() : chosen;
    }
    // The one that was chosen, now or earlier, and that holds this sound. Empty for a sound in the usual folder.
    std::filesystem::path chosenPlaceOf(const OwnSound& sound)
    {
        const auto place = placeOf(sound.file);
        return std::ranges::find(usual, place) == usual.end() ? place : std::filesystem::path{};
    }
    // Where this sound gets a new file when it cannot keep the one that it has.
    std::filesystem::path folderOf(const KnownSound& own)
    {
        return chosenPlaceOf(own.sound).empty() ? pathOf(usual.back(), own.folder) : own.sound.file.parent_path();
    }

    std::filesystem::path placeOf(const std::filesystem::path& sound)
    {
        const auto isAround = [&](const auto& place) { return nameInHome(disk, place, sound).has_value(); };
        const auto found = std::ranges::find_if(places, isAround);
        return found == places.end() ? places.front() : *found;
    }
    std::filesystem::path homeOf(const std::filesystem::path& sound)
    {
        return hasHome ? placeOf(sound).parent_path() : std::filesystem::path{};
    }

    // For all sounds in this place. One of them can be a link to another drive.
    HomeThen homeAround(const std::filesystem::path& place)
    {
        return hasHome ? homeNow(disk, place.parent_path(), place / "sound") : HomeThen{};
    }
    KnownSound knownAs(OwnSound sound, const std::string& folder)
    {
        const auto home = homeAround(placeOf(sound.file));
        return {std::move(sound), folder, home};
    }
    // Somebody can have put another stick into its place. A copied home folder gets a new mark at its first start,
    // which changes nothing.
    bool isIn(const HomeThen& home, const OwnSound& sound)
    {
        const auto place = placeOf(sound.file);
        const auto isSame = isStillIn(disk, place.parent_path(), place / "sound", home);
        const auto isOnSameDrive = !home.drive.empty() && homeAround(place).drive == home.drive;
        return isSame == IsSame::yes || (isSame == IsSame::unknown && isOnSameDrive);
    }
    bool isInSameHome(const KnownSound& own)
    {
        return !hasHome || isIn(own.home, own.sound) || (own.toldAbout && isIn(*own.toldAbout, own.sound));
    }
    // Then nothing may be done with this file. The next try can also be about the one that is there now.
    std::optional<Error> whyNotInItsHome(KnownSound& own, Error whenItIsAnother)
    {
        if (const auto place = chosenPlaceOf(own.sound);
            !place.empty() && disk.look(place) != iconsequence::Found::folder)
            return cannotSave(DiskResult::unreachable);
        if (isInSameHome(own))
            return std::nullopt;
        const auto place = placeOf(own.sound.file);
        if (disk.look(place) == iconsequence::Found::unreachable)
            return cannotSave(DiskResult::unreachable);
        own.toldAbout = homeAround(place);
        return whenItIsAnother;
    }

    // Whether something else is in this file than the list shows, or can be.
    std::optional<Error> whyNotKnown(KnownSound& own)
    {
        if (own.sound.report.keepOriginal())
            return itsFileStaysAsItIs(own.sound.report);
        if (auto why = whyNotInItsHome(own, itsFileHasChanged()))
            return why;
        Checksum now;
        if (const auto result = disk.checksum(disk.resolved(own.sound.file), now); result != DiskResult::done)
            return itsFileIs(result);
        return now == own.sound.content ? std::nullopt : std::optional{itsFileHasChanged()};
    }

    static std::filesystem::path pathOf(const std::filesystem::path& place, const std::string& folder)
    {
        return folder.empty() ? place : place / iconsequence::pathOf(folder);
    }

    std::vector<std::string> foldersInside(const std::filesystem::path& place)
    {
        std::vector<std::string> names;
        static_cast<void>(disk.listFolders(place, names)); // When there is no folder yet, there are none in it.
        std::erase_if(names, [](const std::string& name) { return name.starts_with('.'); });
        std::ranges::sort(names);
        return names;
    }

    bool hasSoundIn(const std::filesystem::path& file) const
    {
        const auto real = disk.resolved(file);
        return std::ranges::any_of(known,
                                   [&](const auto& one) { return disk.resolved(one.second.sound.file) == real; }) ||
               std::ranges::any_of(waiting, [&](const auto& one) { return one.second.end.file == real; });
    }

    // With the whole path if it is not in the first place, because the same name can be in both.
    juce::String nameToTell(const std::filesystem::path& place, const juce::String& name) const
    {
        return place == places.front() ? name : fileOf(place).getChildFile(name).getFullPathName();
    }

    void addNew(std::vector<OwnSound> sounds, const std::filesystem::path& place, const std::string& folder,
                NewOnDisk& found)
    {
        for (auto& sound : sounds)
            if (!hasSoundIn(sound.file) && withoutNumber.insert(sound.file).second)
                found.sounds.push_back({std::move(sound), nameInList(folder), homeAround(place)});
    }

    // A folder in there shows in the list when a sound has come from it, or when it is empty. The others can be about
    // anything, and so can one that nobody may open.
    void readChosen(const std::string& folder, NewOnDisk& found)
    {
        const auto path = pathOf(chosen, folder);
        auto read = readOwnSounds(disk, path, rules);
        if (!read)
            return;
        for (const auto& [file, error] : read.value().notOpened)
            found.unreadable.push_back({nameToTell(chosen, nameInFolder(folder, file)), error});
        for (const auto& own : read.value().sounds)
            found.opened.add(nameToTell(chosen, nameInFolder(folder, own.file)));
        const auto soundsBefore = found.sounds.size();
        addNew(std::move(read).value().sounds, chosen, folder, found);
        if (found.sounds.size() > soundsBefore || isEmpty(path))
            found.folders.push_back(nameInList(folder));
    }

    bool isEmpty(const std::filesystem::path& folder)
    {
        std::vector<FileInFolder> files;
        const auto isListed = disk.list(folder, files) == DiskResult::done;
        std::erase_if(files, [](const FileInFolder& file) { return file.name.starts_with('.'); });
        return isListed && files.empty() && foldersInside(folder).empty();
    }

    void read(const std::filesystem::path& place, Found& found)
    {
        if (const auto wasRead = read(place, {}, found); !wasRead) {
            found.error = wasRead.error();
            return;
        }
        for (const auto& name : foldersInside(place))
            if (const auto wasRead = read(place, name, found); wasRead)
                found.opened.add(nameToTell(place, toText(name)));
            else
                found.unreadable.push_back({nameToTell(place, toText(name)), wasRead.error()});
    }

    Status read(const std::filesystem::path& place, const std::string& folder, Found& found)
    {
        auto read = readOwnSounds(disk, pathOf(place, folder), rules);
        if (!read)
            return read.error();
        for (const auto& [file, error] : read.value().notOpened)
            found.unreadable.push_back({nameToTell(place, nameInFolder(folder, file)), error});
        const auto home = homeAround(place);
        const auto listed = nameInList(folder);
        // Two folders on the disk can be one in the list. Then two sounds can have the same name.
        const auto isShared =
            std::ranges::any_of(found.folders, [&](const auto& other) { return isSameName(other, listed); });
        found.folders.push_back(listed);
        for (auto own : read.value().sounds) {
            found.opened.add(nameToTell(place, nameInFolder(folder, own.file)));
            const auto number = static_cast<OwnPresetNumber>(found.sounds.size() + 1);
            if (isShared)
                own.sound.name = freeName({own.sound, listed, own.report, number});
            found.sounds.push_back({own.sound, listed, own.report, number});
            known.insert_or_assign(number, KnownSound{std::move(own), listed, home});
        }
        return Done{};
    }

    Saved remember(const OwnPreset& preset, SavedSound saved, std::uint64_t number)
    {
        if (saved.sound) {
            known.insert_or_assign(preset.number, knownAs(*saved.sound, preset.folder));
            newestKnown[preset.number] = number;
        }
        if (saved.end.saved)
            savedPlaces.saved(saved.end.file);
        if (saved.end.finished) // Or else it is told first, and tried again later.
            settleSaver();
        else if (!saved.end.note.empty())
            waiting.insert_or_assign(saved.end.note, WaitingSave{saved.end, preset, number});
        return {std::move(saved), takeNews(), nameOf(preset.number).value_or(preset.sound.name)};
    }

    Disk& disk;
    const std::vector<std::filesystem::path> usual;
    std::vector<std::filesystem::path> places; // The usual ones, and then every folder that was chosen in this run.
    std::filesystem::path chosen;              // Empty while new sounds go to the usual folder.
    bool missedChosen = false;
    const bool hasHome; // On a Mac, there is none.
    const SoundRules rules;
    FileSaver saver;
    std::map<OwnPresetNumber, KnownSound> known;
    std::set<std::filesystem::path> withoutNumber;        // From findNew(), until add().
    std::map<std::filesystem::path, WaitingSave> waiting; // By the note of the SaveEnd.
    std::uint64_t newestSave = 0;
    std::map<OwnPresetNumber, std::uint64_t> newestKnown; // The save that `known` is from.
    std::vector<SaveEnd> news;
    SavedPlaces savedPlaces;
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
    for (const auto& folder : found.folders)
        list.putFolder(folder);
    for (const auto& preset : found.sounds)
        list.put(preset);
    isRead = true;
    changes.sendChangeMessage();
    if (found.error)
        ask(questions::soundsNotRead(*found.error), {});
    tellAboutUnreadable(found, toldSoundsSetting);
    tell(found.news);
}

// Work that makes the file of this sound follow the list, or with 0 a folder. The app does not close before it is done.
template <typename Work, typename Then>
void OwnPresetsOnDisk::changeFiles(OwnPresetNumber sound, Work work, Then then)
{
    changesRunning.insert(sound);
    const auto workInFolder = [this, work = std::move(work)] {
        auto answer = work();
        return std::pair{std::move(answer), files->hasMissedChosenFolder()};
    };
    background.run(workInFolder, [this, sound, then = std::move(then)](const auto& done) {
        changesRunning.erase(changesRunning.find(sound));
        if (!changesRunning.contains(sound))
            oldNames.erase(sound);
        then(done.first);
        if (done.second)
            chosenFolderIsGone();
    });
}

Status OwnPresetsOnDisk::makeFolder(const std::string& name)
{
    if (!isRead)
        return stillReading();
    if (auto made = list.makeFolder(name); !made)
        return made;
    changeFiles(
        0, [this, name] { return files->makeFolder(name); },
        [this, name](const Status& made) {
            if (made)
                return;
            list.removeFolderIfEmpty(name);
            changes.sendChangeMessage();
            ask(questions::folderNotMade(toText(name), made.error()), {});
        });
    return Done{};
}

Status OwnPresetsOnDisk::save(OwnPreset preset)
{
    if (!isRead)
        return stillReading();
    const auto id = preset.id();
    if (auto isNew = list.save(std::move(preset)); !isNew)
        return isNew;
    write(*list.find(id));
    return Done{};
}

Status OwnPresetsOnDisk::replace(OwnPresetNumber sound, OwnPreset preset)
{
    if (!isRead)
        return stillReading();
    if (auto isReplaced = list.replace(sound, std::move(preset)); !isReplaced)
        return isReplaced;
    write(*list.find(sound));
    return Done{};
}

void OwnPresetsOnDisk::write(const OwnPreset& preset)
{
    changeFiles(
        preset.number, [this, preset] { return files->save(preset); },
        [this, preset](const Saved& saved) { showWritten(preset, saved); });
}

void OwnPresetsOnDisk::showWritten(const OwnPreset& preset, const Saved& saved)
{
    const auto& end = saved.sound.end;
    rememberEnd(preset.number, end);
    if (end.saved)
        fileWasSaved(end);
    showName(preset.number, saved.name);
    if (saved.newNameWasTaken)
        ask(questions::soundGotOtherName(toText(preset.sound.name), toText(saved.name)), {});
    if (!end.saved && end.finished && !isFinishing) // Or else finish() asks about it.
        ask(questions::soundNotSaved(toText(saved.name), end.error), {});
    tellAboutFilesOf(end);
    tell(saved.news);
}

// The list shows the sound at once, as with every change, and goes back when nothing was written.
void OwnPresetsOnDisk::saveOver(OwnPresetNumber sound, OwnPreset preset, std::function<void(const SavedOver&)> then)
{
    const auto* old = list.find(sound);
    const auto before = old != nullptr ? *old : OwnPreset{};
    if (const auto isReplaced = list.replace(sound, std::move(preset)); !isReplaced)
        return then({SavedOver::End::refused, isReplaced.error().message});
    const auto wanted = *list.find(sound);
    changeFiles(
        sound, [this, wanted] { return files->saveIfKnown(wanted); },
        [this, wanted, before, then = std::move(then)](const SavedIfKnown& answer) {
            const auto& end = answer.saved.sound.end;
            if (answer.refused) {
                takeBack(answer.before.value_or(before));
                tell(answer.saved.news);
                return then(
                    {SavedOver::End::refused, answer.refused->message, answer.refused->kind == ErrorKind::fileMissing});
            }
            if (!end.saved && end.finished) {
                takeBack(answer.before.value_or(before));
                ask(questions::soundNotSavedOver(toText(wanted.sound.name), end.error), {});
                tellAboutFilesOf(end);
                tell(answer.saved.news);
                return then({SavedOver::End::failed});
            }
            showWritten(wanted, answer.saved);
            then({end.saved ? SavedOver::End::saved : SavedOver::End::failed});
        });
}

// Behind its last save, because the files follow one after the other.
void OwnPresetsOnDisk::whenSaved(OwnPresetNumber sound, std::function<void(const OwnPresetId&)> then)
{
    background.run([] { return true; },
                   [this, sound, then = std::move(then)](bool) {
                       if (const auto* saved = list.find(sound); saved != nullptr && !isNotSaved(sound))
                           then(saved->id());
                   });
}

void OwnPresetsOnDisk::takeBack(const OwnPreset& before)
{
    if (list.find(before.number) == nullptr || changesRunning.contains(before.number))
        return; // Somebody has renamed or deleted it since then, or saved it once more.
    list.put(before);
    changes.sendChangeMessage();
}

Status OwnPresetsOnDisk::rename(const OwnPresetId& id, const std::string& newName)
{
    if (!isRead)
        return stillReading();
    if (auto renamed = list.rename(id, newName); !renamed)
        return renamed;
    const auto renamed = *list.find(OwnPresetId{newName, id.folder});
    const auto lateOne = numberForLateRename(renamed);
    oldNames.emplace(renamed.number, id);
    const auto work = [this, id, renamed, lateOne] { return files->rename(renamed, id.name, lateOne); };
    changeFiles(renamed.number, work, [this, id, renamed](const Saved& saved) {
        const auto& end = saved.sound.end;
        if (saved.sound.oldOneStays)
            ask(questions::oldSoundStays(toText(id.name), toText(renamed.sound.name)), {});
        tellAboutFilesOf(end);
        tell(saved.news);
        if (end.saved) {
            rememberEnd(renamed.number, end);
            if (saved.oldFile)
                fileIsGone(*saved.oldFile);
            fileWasSaved(end);
        } else if (!end.finished) {
            auto late = renamed;
            late.number = saved.lateOne;
            lateRenames.insert_or_assign(end.note, LateRename{late, renamed.number});
            if (saved.lateOne == renamed.number && isNotSaved(renamed.number)) // Its new settings come with the name.
                rememberEnd(renamed.number, end);
        }
        showName(renamed.number, saved.name);
        if (saved.earlierTry) {
            list.put(*saved.earlierTry);
            changes.sendChangeMessage();
        }
        if (!end.saved)
            ask(questions::soundNotRenamed(id, end.error), {});
    });
    return Done{};
}

// The same as for an earlier try with this name, so that its file goes when the new try works.
OwnPresetNumber OwnPresetsOnDisk::numberForLateRename(const OwnPreset& renamed)
{
    const auto earlier = std::ranges::find_if(lateRenames, [&](const auto& one) {
        const auto& [late, from] = one.second;
        return from == renamed.number && isSamePreset(late.id(), renamed.id());
    });
    return earlier == lateRenames.end() ? list.newNumber() : earlier->second.renamed.number;
}

Status OwnPresetsOnDisk::remove(const OwnPresetId& id)
{
    if (!isRead)
        return stillReading();
    const auto* found = list.find(id);
    const auto removed = found != nullptr ? *found : OwnPreset{};
    if (auto isGone = list.remove(id); !isGone)
        return isGone;
    oldNames.emplace(removed.number, id);
    changeFiles(
        removed.number, [this, sound = removed.number] { return files->remove(sound); },
        [this, removed](const auto& result) {
            const auto& isGone = result.isGone;
            tell(result.news);
            if (isGone) {
                if (result.file)
                    fileIsGone(*result.file);
                std::erase_if(notSaved, [&](const NotSaved& one) { return one.sound == removed.number; });
                return;
            }
            auto still = removed;
            still.sound.name = result.name;
            list.put(still);
            changes.sendChangeMessage();
            ask(questions::soundNotDeleted(still.id(), isGone.error()), {});
        });
    return Done{};
}

Status OwnPresetsOnDisk::mayTake(const OwnPresetId& id, OwnPresetNumber sound)
{
    const auto isOldName = std::ranges::any_of(
        oldNames, [&](const auto& one) { return one.first != sound && isSamePreset(one.second, id); });
    const auto late = std::ranges::find_if(lateRenames, [&](const auto& one) {
        return one.second.from != sound && isSamePreset(one.second.renamed.id(), id);
    });
    if (late != lateRenames.end())
        lookAfterLateRename(late->second.renamed.number);
    return isOldName || late != lateRenames.end() ? Status{nameIsStillInUse()} : Status{Done{}};
}

void OwnPresetsOnDisk::lookForNew()
{
    background.run([this] { return files->findNew(); }, [this](const NewOnDisk& found) { addToList(found); });
}

void OwnPresetsOnDisk::newFilesGoTo(const juce::File& chosen)
{
    background.run([this, folder = chosen == juce::File{} ? std::filesystem::path{}
                                                          : pathTo(chosen)] { return files->useFolder(folder); },
                   [this](const NewOnDisk& found) {
                       addToList(found);
                       if (!found.opened.isEmpty() || !found.unreadable.empty())
                           tellAboutUnreadable(found, toldChosenSoundsSetting);
                   });
}

void OwnPresetsOnDisk::addToList(const NewOnDisk& found)
{
    const auto foldersBefore = list.folders().size();
    for (const auto& folder : found.folders)
        list.putFolder(folder);
    if (list.folders().size() != foldersBefore)
        changes.sendChangeMessage();
    std::map<OwnPresetNumber, KnownSound> numbered;
    for (auto known : found.sounds) {
        auto& own = known.sound;
        const auto isTaken = [&](const juce::String& name) {
            return list.find(OwnPresetId{name.toStdString(), known.folder}) != nullptr;
        };
        if (const auto name = toText(own.sound.name); isTaken(name))
            own.sound.name = nextFreeName(name, isTaken).toStdString();
        const auto number = list.newNumber();
        list.put({own.sound, known.folder, own.report, number});
        numbered.emplace(number, std::move(known));
    }
    if (numbered.empty())
        return;
    changes.sendChangeMessage();
    background.run([this, numbered] { return files->add(numbered), true; }, [](bool) {});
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
    return changesRunning.empty() &&
           std::ranges::equal(onlyInList(), agreedToLose, [](const OwnPreset& now, const OwnPreset& then) {
               return now.folder == then.folder && now.sound == then.sound;
           });
}

void OwnPresetsOnDisk::rememberEnd(OwnPresetNumber sound, const SaveEnd& end)
{
    std::erase_if(notSaved, [&](const NotSaved& other) { return other.sound == sound; });
    if (!end.saved)
        notSaved.push_back({sound, end});
}

bool OwnPresetsOnDisk::isNotSaved(OwnPresetNumber sound) const
{
    return std::ranges::any_of(notSaved, [&](const NotSaved& one) { return one.sound == sound; });
}

std::vector<OwnPreset> OwnPresetsOnDisk::onlyInList() const
{
    std::vector<OwnPreset> found;
    std::ranges::copy_if(all(), std::back_inserter(found),
                         [this](const OwnPreset& own) { return isNotSaved(own.number); });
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
        if (end.saved) {
            std::erase_if(notSaved, [&](const NotSaved& one) { return one.end.note == end.note; });
            fileWasSaved(end);
        }
        showLateRename(end);
        if (end.finished && end.leftThere.empty())
            ask(questions::saveEndedLater(end), {});
        else
            tellAboutFilesOf(end);
    }
}

// The list calls a sound what the disk calls it. The answer to its last change decides.
void OwnPresetsOnDisk::showName(OwnPresetNumber sound, const std::string& onDisk)
{
    const auto* own = list.find(sound);
    if (own == nullptr || own->sound.name == onDisk || changesRunning.contains(sound))
        return;
    auto named = *own;
    named.sound.name = onDisk;
    list.put(named);
    changes.sendChangeMessage();
}

// The list has gone back to the old name, and now there is a file with the new one too.
void OwnPresetsOnDisk::showLateRename(const SaveEnd& end)
{
    const auto late = lateRenames.find(end.note);
    if (late == lateRenames.end() || (!end.saved && !end.finished))
        return;
    const auto& [renamed, from] = late->second;
    const auto* sameName = list.find(renamed.id());
    if (end.saved && renamed.number == from)
        showName(from, renamed.sound.name);
    else if (end.saved && (sameName == nullptr || sameName->number != from)) { // Or else it is being renamed again.
        list.put(renamed);
        changes.sendChangeMessage();
    }
    lateRenames.erase(late);
}

// Nobody tells how it ended when the person gave it up, or when its sound was changed again.
void OwnPresetsOnDisk::lookAfterLateRename(OwnPresetNumber lateOne)
{
    if (changesRunning.contains(lateOne)) // Such as an earlier look, on a slow drive.
        return;
    changeFiles(
        lateOne, [this, lateOne] { return files->lookAgain(lateOne); },
        [this, lateOne](const LookedAgain& looked) {
            tell(looked.news);
            if (!looked.canStillEnd)
                std::erase_if(lateRenames, [&](const auto& one) { return one.second.renamed.number == lateOne; });
        });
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

// What the person has heard so far. The builds for testers up to number 33 did not say in which folder a sound is.
juce::StringArray OwnPresetsOnDisk::toldSoFar(const Opened& found, const juce::String& setting) const
{
    if (settings.containsKey(setting) || setting == toldChosenSoundsSetting)
        return juce::StringArray::fromLines(settings.getValue(setting));
    auto older = juce::StringArray::fromLines(settings.getValue(olderToldSoundsSetting));
    juce::StringArray told;
    for (const auto& [name, error] : found.unreadable) {
        const auto line = lineAbout(name, error);
        const auto place = older.contains(line) ? line : line.substring(name.lastIndexOfAnyOf("/\\") + 1);
        if (older.contains(place))
            told.add(line);
        older.removeString(place); // It stands for one sound, also if another folder has one with the same name.
    }
    return told;
}

// Once for each file and reason, and again only if the file was there for a whole start in between, so that two starts
// in a row could open it. A sound on a stick or in the cloud can be back at one start and gone at the next.
void OwnPresetsOnDisk::tellAboutUnreadable(const Opened& found, const juce::String& setting)
{
    const auto isOpen = [&](const juce::String& line) {
        return std::ranges::any_of(found.opened, [&](const auto& name) { return line.startsWith(name + ": "); });
    };
    juce::StringArray told;
    juce::StringArray toKeep; // The same with their marks. It is one setting, so that both come from the same copy.
    for (const auto& kept : toldSoFar(found, setting)) {
        const auto openedLastTime = kept.endsWith(hasOpenedAgain);
        const auto line = openedLastTime ? kept.dropLastCharacters(1) : kept;
        const auto opensNow = isOpen(line);
        if (!(opensNow && openedLastTime) && told.addIfNotAlreadyThere(line))
            toKeep.add(opensNow ? line + hasOpenedAgain : line);
    }
    juce::StringArray news;
    for (const auto& [name, error] : found.unreadable) {
        const auto line = lineAbout(name, error);
        if (told.addIfNotAlreadyThere(line))
            news.add(line);
    }
    toKeep.addArray(news);
    settings.setValue(setting, toKeep.joinIntoString("\n"));
    if (!news.isEmpty())
        ask(questions::soundsNotOpened(news), {});
}

} // namespace iconsequence
