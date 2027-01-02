#include "OwnPresetsOnDisk.h"
#include "../synth/OwnWaves.h"
#include "Paths.h"
#include "SavedPlaces.h"
#include "songfile/format/FileKind.h"
#include "songfile/storage/FileNames.h"
#include "songfile/storage/Places.h"
#include "songfile/storage/SoundFolders.h"

namespace iconsequence {

namespace {
const juce::String toldSoundsSetting = "files.toldSounds";
const juce::String toldChosenSoundsSetting = "files.toldChosenSounds"; // About those in the chosen folder.
const juce::String olderToldSoundsSetting = "files.unreadableSounds";
const juce::String hasOpenedAgain = "\t"; // At the end of such a line.
const juce::String withoutCustom1Setting = "files.withoutCustom1"; // Until a sound is in there again.

Error stillReading(const std::string& noun)
{
    return {ErrorKind::refused, "Your own " + noun + "s are still being read. Try again in a moment."};
}

Error stillSaving(const std::string& noun)
{
    return {ErrorKind::refused, "The last save of this " + noun +
                                    " is not finished yet. The app tells you when it is. Then you can try again."};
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
Error itsFileIs(DiskResult result, const std::string& noun)
{
    if (result == DiskResult::missing)
        return {ErrorKind::fileMissing, "The file of this " + noun + " is gone."};
    if (result == DiskResult::unreachable)
        return cannotSave(result);
    return {ErrorKind::cannotRead, "The file of this " + noun + " cannot be read."};
}

Error itsFileStaysAsItIs(const ReadReport& report, const std::string& noun)
{
    return {ErrorKind::refused,
            report.newer ? "This " + noun + " is from a newer version." : "The file of this " + noun + " was damaged."};
}

Error itsFileHasChanged(const std::string& noun)
{
    return {ErrorKind::refused, "Something else has changed the file of this " + noun + "."};
}

Error nameIsTaken(const std::string& noun)
{
    return {ErrorKind::refused, "This folder already has a " + noun + " with this name."};
}

Error nameIsStillInUse()
{
    return {ErrorKind::refused, "This name is still in use while an earlier change is being saved. "
                                "Try again in a moment, or choose another name."};
}

Error otherThingsInFolder()
{
    return {ErrorKind::cannotWrite, "Something else is in this folder, so it keeps its name."};
}

// Custom 1 is the Sounds folder itself, and the waves need theirs. So only the sounds in them can go.
template <typename Content>
bool staysOnDisk(const std::string& folder)
{
    return folder.empty() || (canBeWave<Content> && isFolderOfWaves(folder));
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

template <typename Content>
struct OwnPresetsOnDiskOf<Content>::Unreadable {
    juce::String name; // Of a sound, or of a folder with sounds. No two are the same: each is told once.
    Error error;
};

template <typename Content>
struct OwnPresetsOnDiskOf<Content>::Opened {
    juce::StringArray opened; // The names of sounds and folders, as in Unreadable.
    std::vector<Unreadable> unreadable;
};

template <typename Content>
struct OwnPresetsOnDiskOf<Content>::Found : Opened {
    std::vector<std::string> folders;
    std::vector<OwnPreset> sounds;
    std::vector<SaveEnd> news;
    std::optional<Error> error;
};

template <typename Content>
struct OwnPresetsOnDiskOf<Content>::Saved {
    SavedSound sound;
    std::vector<SaveEnd> news; // About earlier tries and other files.
    OwnPresetId id = {};       // What the sound is called now, and its folder.
    bool newNameWasTaken = false;
    OwnPresetNumber lateOne = 0;              // After a rename: the sound that has the new name when it ends late.
    std::optional<DeletedFile> oldFile = {};  // After a rename: the one that it had until then.
    std::optional<OwnPreset> earlierTry = {}; // After a rename that failed: the file of an earlier one is there.
};

template <typename Content>
struct OwnPresetsOnDiskOf<Content>::MovedOnDisk {
    RenameEnd end;
    std::vector<SaveEnd> news;
    OwnPresetId id;                  // As in Saved.
    std::optional<Saved> saved = {}; // Instead of the end, for a sound that had no file yet.
};

template <typename Content>
struct OwnPresetsOnDiskOf<Content>::RenamedFolder {
    Status isRenamed;
    std::vector<SaveEnd> news = {};
    std::vector<RenameEnd> files = {};
    std::map<OwnPresetNumber, OwnPresetId> sounds = {}; // That are in either folder now.
};

template <typename Content>
struct OwnPresetsOnDiskOf<Content>::SavedIfKnown {
    std::optional<Error> refused; // Then nothing was written.
    Saved saved;
    std::optional<OwnPreset> before; // What was in its file. The list can show an earlier try by then.
};

template <typename Content>
struct OwnPresetsOnDiskOf<Content>::LookedAgain {
    std::vector<SaveEnd> news;
    bool canStillEnd = false; // Or else the drive has answered.
};

template <typename Content>
struct OwnPresetsOnDiskOf<Content>::KnownSound {
    OwnSound sound;
    std::string folder;
    HomeThen home;                          // Where it was when the app read or wrote it.
    std::optional<HomeThen> toldAbout = {}; // Another one that was in its place, and the person has heard that.
};

template <typename Content>
struct OwnPresetsOnDiskOf<Content>::NewOnDisk : Opened {
    std::vector<std::string> folders;
    std::vector<KnownSound> sounds;
    std::set<OwnPresetNumber> retired;
    std::vector<std::string> missingFolders;
};

// What is on the disk, and every step that touches it.
//
// It knows a sound by its number. The list can give a name to another sound before the drive has let go of it.
template <typename Content>
class OwnPresetsOnDiskOf<Content>::Files {
public:
    struct Removed {
        Status isGone;
        std::vector<SaveEnd> news;
        OwnPresetId id = {};                  // Of a sound that is still there.
        std::optional<DeletedFile> file = {}; // That it had, and that is gone now.
    };

    Files(Disk& usedDisk, const AppFolders& folders, const OwnPlace& place, Rules soundRules)
        : disk(usedDisk),
          usual(placesOf(folders, place)),
          levelsBelowHome(place.levelsBelowHome),
          inChosen(iconsequence::pathOf(place.inChosen.toStdString())),
          places(usual),
          hasHome(folders.home != juce::File{}),
          rules(std::move(soundRules)),
          saver(disk, pathTo(place.saves), pathTo(folders.home)),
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
                auto read = readOwnSounds<Content>(disk, pathOf(place, folder), rules);
                if (!read)
                    continue;
                found.folders.push_back(folderNamed(folder, words));
                addNew(std::move(read).value().sounds, place, folder, found);
            }
        }
        return found;
    }

    // Keep the numbers of unchanged files. A new file at the same path must not inherit permission to overwrite it.
    NewOnDisk changesOutside(const std::vector<std::string>& folders, const std::set<OwnPresetNumber>& unsaved)
    {
        NewOnDisk found;
        std::map<std::filesystem::path, OwnPresetNumber> byPath;
        for (const auto& [number, entry] : known) {
            const auto& file = entry.sound.file;
            byPath.emplace(disk.resolved(file), number);
            // A missing parent makes the file itself look unreachable.
            const auto missing = disk.look(file) == iconsequence::Found::nothing ||
                                 disk.look(file.parent_path()) == iconsequence::Found::nothing;
            if (missing && !unsaved.contains(number) && !isStillSaving(number) &&
                disk.look(placeOf(file)) == iconsequence::Found::folder)
                found.retired.insert(number);
        }
        for (const auto& name : folders)
            if (!name.empty() && missingFromLibraries(name))
                found.missingFolders.push_back(name);

        std::set<std::filesystem::path> seen;
        for (const auto& place : placesThatAreThere()) {
            auto inside = foldersInside(place);
            inside.insert(inside.begin(), std::string{});
            for (const auto& folder : inside) {
                const auto path = pathOf(place, folder);
                auto read = readOwnSounds<Content>(disk, path, rules);
                if (!read)
                    continue;
                const auto listed = folderNamed(folder, words);
                if (!read.value().sounds.empty() || std::ranges::find(usual, place) != usual.end() || isEmpty(path))
                    found.folders.push_back(listed);
                for (auto& sound : read.value().sounds) {
                    const auto real = disk.resolved(sound.file);
                    if (!seen.insert(real).second || withoutNumber.contains(sound.file))
                        continue;
                    if (const auto old = byPath.find(real); old != byPath.end()) {
                        const auto number = old->second;
                        if (known.at(number).sound.content == sound.content || unsaved.contains(number) ||
                            isStillSaving(number))
                            continue;
                        found.retired.insert(number);
                    } else if (std::ranges::any_of(waiting, [&](const auto& one) { return one.second.end.file == real; }))
                        continue;
                    found.sounds.push_back({std::move(sound), listed, homeAround(place)});
                }
            }
        }
        return found;
    }

    // New sounds and folders go there from now on, or into the usual folder when it is empty. Those that were read or
    // written elsewhere stay where they are, and the list keeps them. Returns what is in the chosen folder.
    NewOnDisk useFolder(const std::filesystem::path& folder)
    {
        NewOnDisk found;
        chosen = folder.empty() || inChosen.empty() ? folder : folder / inChosen;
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
    void add(const std::map<OwnPresetNumber, KnownSound>& sounds, const std::set<OwnPresetNumber>& retired)
    {
        for (const auto number : retired)
            known.erase(number);
        for (const auto& [number, sound] : sounds) {
            known.insert_or_assign(number, sound);
            withoutNumber.erase(sound.sound.file);
        }
    }

    Status makeFolder(const std::filesystem::path& place, const std::string& name)
    {
        auto made = makeSoundFolder<Content>(disk, pathOf(place, name));
        if (made)
            knownFolders[place].insert(name);
        return made;
    }

    std::pair<Status, NewOnDisk> makeOrReadFolder(const std::string& name)
    {
        const auto place = placeForNew();
        const auto folder = pathOf(place, name);
        const auto made = makeFolder(place, name);
        NewOnDisk found;
        if (!made)
            return {made, {}};
        if (auto read = readOwnSounds<Content>(disk, folder, rules))
            addNew(std::move(read).value().sounds, place, name, found);
        return {made, std::move(found)};
    }

    // Goes into the file of this sound and of no other. Without one, it gets a new file and a name that is free.
    Saved save(OwnPreset preset)
    {
        settleSaver(); // An earlier save of this sound can end now, and then its file is the one to replace.
        lookAfterGiveUp(preset.number);
        const auto old = known.find(preset.number);
        const auto onDisk = idOnDisk(preset.number);
        if (onDisk)
            preset.folder = onDisk->folder; // Only move() changes that, and it can have failed.
        const auto isNew = !onDisk;
        const auto wanted = std::exchange(preset.sound.name, freeName(preset));
        if (old != known.end())
            if (auto why = whyNotInItsHome(old->second, changedSinceRead()))
                return {{.end = {.trouble = SaveTrouble::other, .error = std::move(*why)}},
                        takeNews(),
                        {old->second.sound.sound.name, old->second.folder}};
        const auto* inPlaceOf = old == known.end() ? nullptr : &old->second.sound;
        const auto folder =
            inPlaceOf == nullptr ? pathOf(placeForNew(), preset.folder) : folderOf(old->second, preset.folder);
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
    // The new name can be in another folder.
    Saved rename(OwnPreset renamed, const OwnPresetId& oldId, OwnPresetNumber lateOne)
    {
        settleSaver();
        lookAfterGiveUp(renamed.number);
        lookAfterGiveUp(lateOne);
        if (const auto onDisk = idOnDisk(renamed.number); onDisk && isSameName(renamed.folder, oldId.folder))
            renamed.folder = onDisk->folder; // As for save().
        const auto idNow = [&] { // It goes back to the old name when the disk has no file of it.
            auto old = renamed;
            old.sound.name = oldId.name;
            old.folder = oldId.folder;
            return idOnDisk(renamed.number).value_or(OwnPresetId{freeName(old), old.folder});
        };
        const auto earlierTry = [&]() -> std::optional<OwnPreset> {
            const auto found = lateOne == renamed.number ? known.end() : known.find(lateOne);
            if (found == known.end())
                return std::nullopt;
            return OwnPreset{found->second.sound.sound, found->second.folder, found->second.sound.report, lateOne};
        };
        const auto refused = [&](Error why) {
            Saved saved{{.end = {.trouble = SaveTrouble::other, .error = std::move(why)}}, takeNews()};
            saved.id = idNow();
            saved.earlierTry = earlierTry();
            return saved;
        };
        if (isStillSaving(renamed.number) || isStillSaving(lateOne))
            return refused(stillSaving(words.noun));
        if (isTaken(renamed.sound.name, renamed, lateOne))
            return refused(nameIsTaken(words.noun));

        const auto old = known.find(renamed.number);
        if (old != known.end())
            if (auto why = whyNotInItsHome(old->second, changedSinceRead()))
                return refused(std::move(*why));
        const auto earlier = lateOne == renamed.number ? known.end() : known.find(lateOne);
        const auto* inPlaceOf =
            earlier == known.end() || !isInSameHome(earlier->second) ? nullptr : &earlier->second.sound;
        const auto folder =
            old == known.end() ? pathOf(placeForNew(), renamed.folder) : folderOf(old->second, renamed.folder);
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
        result.id = idNow();
        result.lateOne = written.number;
        if (!result.sound.end.saved)
            result.earlierTry = earlierTry();
        return result;
    }

    // In one step, so it is in one of the two folders at any time. It stays in the place where it is now, which can be
    // another one than that for new sounds.
    MovedOnDisk move(const OwnPreset& moved)
    {
        settleSaver();
        lookAfterGiveUp(moved.number);
        const auto old = known.find(moved.number);
        if (old == known.end() && !isStillSaving(moved.number)) { // It could not be saved before.
            auto saved = save(moved);
            const auto id = saved.id;
            return {{}, {}, id, std::move(saved)};
        }
        const auto refused = [&](Error why) {
            return MovedOnDisk{{.trouble = SaveTrouble::other, .error = std::move(why)}, takeNews(), idOf(moved)};
        };
        if (isStillSaving(moved.number))
            return refused(stillSaving(words.noun));
        if (isTaken(moved.sound.name, moved))
            return refused(nameIsTaken(words.noun));
        auto& own = old->second;
        if (auto why = whyNotInItsHome(own, changedSinceRead()))
            return refused(std::move(*why));
        const auto folder = folderFor(placeOf(own.sound.file), moved.folder);
        if (!folder)
            return refused(folder.error());
        auto result = moveOwnSound(disk, saver, folder.value(), own.sound);
        if (result.sound) {
            own = knownAs(std::move(*result.sound), moved.folder);
            savedPlaces.saved(own.sound.file);
        }
        return {std::move(result.end), takeNews(), idOf(moved)};
    }

    // A folder of a chosen folder may hold other programs' files. Its list name stays then.
    Status mayRenameInChosenFolder(const std::filesystem::path& folder)
    {
        std::vector<FileInFolder> inside;
        if (disk.list(folder, inside) != DiskResult::done)
            return Error{ErrorKind::cannotRead,
                         "The folder with your own " + std::string{words.noun} + "s could not be read."};
        if (std::ranges::any_of(inside, [](const FileInFolder& file) {
                return !isMadeBySystem(file) && !isNamedLike(KindOfOwnFile<Content>::file, file.name);
            }))
            return otherThingsInFolder();
        std::vector<std::string> folders, links;
        if (disk.listFolders(folder, folders) != DiskResult::done ||
            disk.listLinksToMissingDrives(folder, links) != DiskResult::done || !folders.empty() || !links.empty())
            return otherThingsInFolder();
        return Done{};
    }

    // In one step for each place that has the folder, with everything in it.
    RenamedFolder renameFolder(const std::string& folder, const std::string& newName)
    {
        settleSaver();
        const auto renameInEachPlace = [&]() -> RenamedFolder {
            for (auto& [number, own] : known)
                if (isSameName(own.folder, folder))
                    if (auto why = whyNotInItsHome(own, changedSinceRead()))
                        return {std::move(*why)};
            for (const auto& place : placesThatAreThere())
                if (std::ranges::find(usual, place) == usual.end())
                    for (const auto& old : foldersOfList(place, folder))
                        if (auto may = mayRenameInChosenFolder(old); !may)
                            return {may.error()};
            RenamedFolder result{Done{}};
            auto isOnDisk = false;
            for (const auto& place : placesThatAreThere()) {
                for (const auto& old : foldersOfList(place, folder)) {
                    if (isStillSavingIn(old))
                        result.isRenamed = stillSaving(words.noun);
                    else
                        result.isRenamed = renameFolder(old, pathOf(place, newName), newName, result.files);
                    if (!result.isRenamed)
                        return result;
                    knownFolders[place].erase(folder);
                    knownFolders[place].insert(newName);
                    isOnDisk = true;
                }
            }
            if (!isOnDisk)
                result.isRenamed = makeFolder(placeForNew(), newName);
            return result;
        };
        auto result = renameInEachPlace();
        for (const auto& [number, own] : known)
            if (isSameName(own.folder, folder) || isSameName(own.folder, newName))
                result.sounds.emplace(number, OwnPresetId{own.sound.sound.name, own.folder});
        result.news = takeNews();
        return result;
    }

    Status mayRemoveFolder(const std::string& folder)
    {
        for (const auto& place : placesThatAreThere())
            for (const auto& path : foldersOfList(place, folder))
                if (auto may = mayRemoveSoundFolder(disk, path); !may)
                    return may;
        return Done{};
    }

    // Only when nothing of the person is in there.
    Status removeFolder(const std::string& folder)
    {
        if (auto may = mayRemoveFolder(folder); !may)
            return may;
        for (const auto& place : placesThatAreThere()) {
            for (const auto& path : foldersOfList(place, folder))
                if (auto removed = removeSoundFolder(disk, path); !removed)
                    return removed;
            knownFolders[place].erase(folder);
        }
        return Done{};
    }

    // `mayGo` is what mayRemoveFolder() has said, for a sound that goes with its folder.
    Removed remove(const OwnPreset& preset, const Status& mayGo)
    {
        if (!mayGo)
            return {mayGo, takeNews(), idOf(preset)};
        const auto sound = preset.number;
        settleSaver();
        lookAfterGiveUp(sound);
        if (isStillSaving(sound)) // Its file could come back after this, and the sound with it.
            return {stillSaving(words.noun), takeNews(), idOf(preset)};
        const auto old = known.find(sound);
        if (old == known.end())
            return {Done{}, takeNews()};
        const auto& own = old->second.sound;
        const auto home = homeNow(disk, homeOf(own.file), own.file);
        if (auto why =
                whyNotInItsHome(old->second, changedSinceAsked(disk.look(own.file) == iconsequence::Found::file)))
            return {std::move(*why), takeNews(), idOf(preset)};
        if (auto removed = removeOwnSound(disk, own); !removed)
            return {std::move(removed), takeNews(), idOf(preset)};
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

    // What the disk calls this sound and in which folder, or will call it when its save ends well.
    std::optional<OwnPresetId> idOnDisk(OwnPresetNumber sound) const
    {
        if (const auto now = known.find(sound); now != known.end())
            return OwnPresetId{now->second.sound.sound.name, now->second.folder};
        const auto save = std::ranges::find_if(
            waiting, [&](const auto& one) { return one.second.number > 0 && one.second.preset.number == sound; });
        return save == waiting.end() ? std::nullopt : std::optional{save->second.preset.id()};
    }

    // A sound that the disk does not have is what the list says.
    OwnPresetId idOf(const OwnPreset& preset) const { return idOnDisk(preset.number).value_or(preset.id()); }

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
        if (const auto now = idOnDisk(preset.number))
            return now->name;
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

    // Also of an earlier run of the app.
    bool isStillSavingIn(const std::filesystem::path& folder) const
    {
        const auto real = disk.resolved(folder);
        return std::ranges::any_of(
            waiting, [&](const auto& one) { return one.second.isOpen() && one.second.end.file.parent_path() == real; });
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
        return {KindOfOwnFile<Content>::finished(save.preset.sound, rules),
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
    static std::vector<std::filesystem::path> placesOf(const AppFolders& folders, const OwnPlace& place)
    {
        std::vector<std::filesystem::path> all{pathTo(place.folder)};
        if (!folders.homeTakesFiles)
            all.push_back(pathTo(place.inDocuments));
        return all;
    }

    // The app can lie in its folder in Documents. Then both places are one folder, perhaps with two names.
    std::vector<std::filesystem::path> differentPlaces()
    {
        const auto& first = usual.front();
        return isOneFolder(disk, first, usual.back()) ? std::vector{first} : usual;
    }

    // Those and the chosen folders, now and earlier, without one on a drive that is not there.
    std::vector<std::filesystem::path> placesThatAreThere()
    {
        auto all = differentPlaces();
        for (const auto& place : places)
            if (std::ranges::find(usual, place) == usual.end() && disk.look(place) == iconsequence::Found::folder)
                all.push_back(place);
        return all;
    }

    // Nothing here ever makes the chosen folder. Else sounds would land in a new and empty one while the real one is on
    // a stick in a drawer.
    std::filesystem::path placeForNew()
    {
        if (!chosen.empty() && !isChosenThere(chosen)) {
            chosen.clear();
            missedChosen = true;
        }
        return chosen.empty() ? usual.back() : chosen;
    }
    // `place` can be a folder of the app in the chosen one. That one is made when something goes there.
    bool isChosenThere(const std::filesystem::path& place)
    {
        return disk.look(inChosen.empty() ? place : place.parent_path()) == iconsequence::Found::folder;
    }
    // The one that was chosen, now or earlier, and that holds this sound. Empty for a sound in the usual folder.
    std::filesystem::path chosenPlaceOf(const OwnSound& sound)
    {
        const auto place = placeOf(sound.file);
        return std::ranges::find(usual, place) == usual.end() ? place : std::filesystem::path{};
    }
    // Where this sound gets a new file when it cannot keep the one that it has. `folder` can be another one than now.
    std::filesystem::path folderOf(const KnownSound& own, const std::string& folder)
    {
        const auto place = placeOf(own.sound.file);
        if (place == usual.front() && place != usual.back())
            return pathOf(usual.back(), folder);
        return isSameName(folder, own.folder) ? own.sound.file.parent_path() : pathOf(place, folder);
    }

    std::filesystem::path placeOf(const std::filesystem::path& sound)
    {
        const auto isAround = [&](const auto& place) { return nameInHome(disk, place, sound).has_value(); };
        const auto found = std::ranges::find_if(places, isAround);
        return found == places.end() ? places.front() : *found;
    }
    std::filesystem::path homeOf(const std::filesystem::path& sound)
    {
        return hasHome ? homeAbove(placeOf(sound)) : std::filesystem::path{};
    }
    std::filesystem::path homeAbove(std::filesystem::path place) const
    {
        for (int levels = levelsBelowHome; levels > 0; --levels)
            place = place.parent_path();
        return place;
    }

    // For all sounds in this place. One of them can be a link to another drive.
    HomeThen homeAround(const std::filesystem::path& place)
    {
        return hasHome ? homeNow(disk, homeAbove(place), place / "sound") : HomeThen{};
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
        const auto isSame = isStillIn(disk, homeAbove(place), place / "sound", home);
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
        if (const auto place = chosenPlaceOf(own.sound); !place.empty() && !isChosenThere(place))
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
            return itsFileStaysAsItIs(own.sound.report, words.noun);
        if (auto why = whyNotInItsHome(own, itsFileHasChanged(words.noun)))
            return why;
        Checksum now;
        if (const auto result = disk.checksum(disk.resolved(own.sound.file), now); result != DiskResult::done)
            return itsFileIs(result, words.noun);
        return now == own.sound.content ? std::nullopt : std::optional{itsFileHasChanged(words.noun)};
    }

    static std::filesystem::path pathOf(const std::filesystem::path& place, const std::string& folder)
    {
        return folder.empty() ? place : place / iconsequence::pathOf(folder);
    }

    // A disconnected library keeps its last known folders, without hiding removals in other libraries.
    bool missingFromLibraries(const std::string& name)
    {
        bool checked = false;
        for (const auto& place : places) {
            if (disk.look(place) == iconsequence::Found::folder) {
                if (disk.look(pathOf(place, name)) != iconsequence::Found::nothing)
                    return false;
                checked = true;
            } else if (std::ranges::any_of(knownFolders[place], [&](const auto& old) { return isSameName(old, name); }))
                return false;
        }
        return checked;
    }

    std::vector<std::string> foldersInside(const std::filesystem::path& place)
    {
        std::vector<std::string> names;
        const auto listed = disk.listFolders(place, names);
        std::erase_if(names, [](const std::string& name) { return name.starts_with('.'); });
        if (listed == DiskResult::done && std::ranges::find(places, place) != places.end())
            knownFolders[place] = {names.begin(), names.end()};
        std::ranges::sort(names);
        return names;
    }

    // Those that the list shows under this name. More than one when somebody has made them by hand.
    std::vector<std::filesystem::path> foldersOnDisk(const std::filesystem::path& place, const std::string& folder)
    {
        std::vector<std::filesystem::path> found;
        for (const auto& name : foldersInside(place))
            if (isSameName(folderNamed(name, words), folder))
                found.push_back(pathOf(place, name));
        return found;
    }

    // The same without what the list does not show from a chosen folder. It only has the same name, see readChosen().
    std::vector<std::filesystem::path> foldersOfList(const std::filesystem::path& place, const std::string& folder)
    {
        auto found = foldersOnDisk(place, folder);
        if (std::ranges::find(usual, place) == usual.end())
            std::erase_if(found, [&](const auto& path) {
                return !isEmpty(path) && !isStillSavingIn(path) && !hasKnownSoundIn(path);
            });
        return found;
    }

    bool hasKnownSoundIn(const std::filesystem::path& folder) const
    {
        const auto real = disk.resolved(folder);
        return std::ranges::any_of(
            known, [&](const auto& one) { return disk.resolved(one.second.sound.file.parent_path()) == real; });
    }

    // Makes it when this place has none yet.
    Result<std::filesystem::path> folderFor(const std::filesystem::path& place, const std::string& folder)
    {
        if (folder.empty())
            return place;
        if (const auto found = foldersOnDisk(place, folder); !found.empty())
            return found.front();
        const auto made = pathOf(place, folder);
        if (const auto isMade = makeFolder(place, folder); !isMade)
            return isMade.error();
        return made;
    }

    Status renameFolder(const std::filesystem::path& old, const std::filesystem::path& now, const std::string& newName,
                        std::vector<RenameEnd>& moved)
    {
        const auto before = disk.resolved(old);
        std::vector<KnownSound*> inside;
        for (auto& [number, own] : known)
            if (disk.resolved(own.sound.file.parent_path()) == before)
                inside.push_back(&own);
        const auto home = homeNow(disk, homeOf(old / "sound"), old / "sound");
        if (auto renamed = renameSoundFolder(disk, old, now); !renamed)
            return renamed;
        const auto after = disk.resolved(now);
        const auto homeAfter = homeNow(disk, homeOf(now / "sound"), now / "sound");
        for (auto* own : inside) {
            const auto name = own->sound.file.filename();
            own->sound.file = now / name;
            own->folder = newName;
            if (!disk.isLink(own->sound.file)) // Or else its file is somewhere else, and still there.
                moved.push_back({.renamed = true,
                                 .before = before / name,
                                 .file = after / name,
                                 .content = own->sound.content,
                                 .homeBefore = home,
                                 .home = homeAfter});
        }
        return Done{};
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
                found.sounds.push_back({std::move(sound), folderNamed(folder, words), homeAround(place)});
    }

    // A folder in there shows in the list when a sound has come from it, or when it is empty. The others can be about
    // anything, and so can one that nobody may open.
    void readChosen(const std::string& folder, NewOnDisk& found)
    {
        const auto path = pathOf(chosen, folder);
        auto read = readOwnSounds<Content>(disk, path, rules);
        if (!read)
            return;
        for (const auto& [file, error] : read.value().notOpened)
            found.unreadable.push_back({nameToTell(chosen, nameInFolder(folder, file)), error});
        for (const auto& own : read.value().sounds)
            found.opened.add(nameToTell(chosen, nameInFolder(folder, own.file)));
        const auto soundsBefore = found.sounds.size();
        addNew(std::move(read).value().sounds, chosen, folder, found);
        if (found.sounds.size() > soundsBefore || isEmpty(path))
            found.folders.push_back(folderNamed(folder, words));
    }

    bool isEmpty(const std::filesystem::path& folder)
    {
        std::vector<FileInFolder> inside;
        const auto isListed = disk.list(folder, inside) == DiskResult::done;
        std::erase_if(inside, [](const FileInFolder& file) {
            return file.name.starts_with('.') || isMadeBySystem(file);
        });
        return isListed && inside.empty() && foldersInside(folder).empty();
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
        auto read = readOwnSounds<Content>(disk, pathOf(place, folder), rules);
        if (!read)
            return read.error();
        for (const auto& [file, error] : read.value().notOpened)
            found.unreadable.push_back({nameToTell(place, nameInFolder(folder, file)), error});
        const auto home = homeAround(place);
        const auto listed = folderNamed(folder, words);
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
        return {std::move(saved), takeNews(), idOf(preset)};
    }

    Disk& disk;
    const std::vector<std::filesystem::path> usual;
    const int levelsBelowHome;                 // As many as below the folder around the chosen one.
    const std::filesystem::path inChosen;      // See OwnPlace.
    std::vector<std::filesystem::path> places; // The usual ones, and then every folder that was chosen in this run.
    std::filesystem::path chosen;              // Empty while new sounds go to the usual folder.
    bool missedChosen = false;
    const bool hasHome; // On a Mac, there is none.
    const Rules rules;
    FileSaver saver;
    std::map<OwnPresetNumber, KnownSound> known;
    std::map<std::filesystem::path, std::set<std::string>> knownFolders;
    std::set<std::filesystem::path> withoutNumber;        // From findNew(), until add().
    std::map<std::filesystem::path, WaitingSave> waiting; // By the note of the SaveEnd.
    std::uint64_t newestSave = 0;
    std::map<OwnPresetNumber, std::uint64_t> newestKnown; // The save that `known` is from.
    std::vector<SaveEnd> news;
    SavedPlaces savedPlaces;
};

OwnPlace placeOf(const AppFolders& folders, const RulesFor<Instrument>&)
{
    return {folders.sounds, folders.homeInDocuments.getChildFile(folders.sounds.getFileName()), folders.saves};
}

OwnPlace placeOf(const AppFolders& folders, const RulesFor<NamedEffect>& rules)
{
    const auto name = toText(rules.folder);
    const auto inDocuments = folders.homeInDocuments.getChildFile(folders.effects.getFileName());
    const auto saves = folders.saves.getSiblingFile("Saves of presets");
    return {folders.effects.getChildFile(name), inDocuments.getChildFile(name), saves.getChildFile(name), 2, "." + name,
            name};
}

template <typename Content>
OwnPresetsOnDiskOf<Content>::OwnPresetsOnDiskOf(const AppFolders& folders, Rules rules, juce::PropertySet& appSettings,
                                                Ask askPerson, Disk& disk)
    : settings(appSettings),
      endOfSettings(placeOf(folders, rules).settings),
      ask(std::move(askPerson)),
      files(std::make_unique<Files>(disk, folders, placeOf(folders, rules), rules))
{
    constexpr int millisecondsBetweenTries = 10'000;
    startTimer(millisecondsBetweenTries);
    background.run([this] { return files->read(); }, [this](const Found& found) { show(found); });
}

template <typename Content>
OwnPresetsOnDiskOf<Content>::~OwnPresetsOnDiskOf()
{
    *alive = false;
}

template <typename Content>
void OwnPresetsOnDiskOf<Content>::show(const Found& found)
{
    for (const auto& folder : found.folders)
        list.putFolder(folder);
    for (const auto& preset : found.sounds)
        list.put(preset);
    if (settings.getBoolValue(withoutCustom1Setting + endOfSettings))
        list.removeFolderIfEmpty({});
    rememberCustom1();
    isRead = true;
    changes.sendChangeMessage();
    if (found.error)
        isNotReadable(*found.error);
    tellAboutUnreadable(found, toldSoundsSetting);
    tell(found.news);
}

template <typename Content>
void OwnPresetsOnDiskOf<Content>::sayItIsNotReadable(const Error& error) const
{
    ask(questions::soundsNotRead(error, words), {});
}

// It is on the disk as long as there are own sounds. So nothing else says that somebody has renamed or deleted it.
template <typename Content>
void OwnPresetsOnDiskOf<Content>::rememberCustom1()
{
    const auto all = list.folders();
    if (std::ranges::find(all, std::string{}) == all.end())
        settings.setValue(withoutCustom1Setting + endOfSettings, true);
    else
        settings.removeValue(withoutCustom1Setting + endOfSettings);
}

// Work that makes the file of this sound follow the list, or with 0 a folder. The app does not close before it is done.
template <typename Content>
template <typename Work, typename Then>
void OwnPresetsOnDiskOf<Content>::changeFiles(OwnPresetNumber sound, Work work, Then then)
{
    rememberCustom1();
    changesRunning.insert(sound);
    auto start = [this, sound, work = std::move(work), then = std::move(then)]() mutable {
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
            if (refreshAgain && changesRunning.empty())
                refreshFromDisk();
        });
    };
    if (firstSaveWaiting.contains(sound))
        heldChanges[sound].push_back(std::move(start));
    else
        start();
}

template <typename Content>
Status OwnPresetsOnDiskOf<Content>::makeFolder(const std::string& name)
{
    return makeFolder(name, std::nullopt);
}

// The folder with the old name is there again when the disk has not made this one for it.
template <typename Content>
Status OwnPresetsOnDiskOf<Content>::makeFolder(const std::string& name, const std::optional<std::string>& oldName)
{
    if (!isRead)
        return stillReading(words.noun);
    if (auto made = list.makeFolder(name); !made)
        return made;
    if (folderNamed(name, words).empty()) { // Custom 1 is back, and nothing has to be made for it.
        rememberCustom1();
        return Done{};
    }
    changeFiles(
        0, [this, name] { return files->makeOrReadFolder(name); },
        [this, name, oldName](const auto& result) {
            const auto& [made, found] = result;
            if (made)
                return addToList(found);
            const auto takeOut = [this, name] {
                list.removeFolderIfEmpty(name);
                changes.sendChangeMessage();
            };
            if (oldName)
                list.putFolder(*oldName);
            takeOut();
            rememberCustom1();
            ask(questions::folderNotMade(toText(name), made.error()), {});
            // Sounds that were on their way into it have come back when this is done.
            background.run([] { return true; }, [takeOut](bool) { takeOut(); });
        });
    return Done{};
}

template <typename Content>
Status OwnPresetsOnDiskOf<Content>::renameFolder(const std::string& folder, const std::string& newName)
{
    if (!isRead)
        return stillReading(words.noun);
    if (staysOnDisk<Content>(folder) || folderNamed(newName, words).empty())
        return moveAll(folder, folderNamed(newName, words));
    if (auto renamed = list.renameFolder(folder, newName); !renamed)
        return renamed;
    changeFiles(
        0, [this, folder, newName] { return files->renameFolder(folder, newName); },
        [this, folder, newName](const RenamedFolder& result) {
            for (const auto& end : result.files)
                fileWasRenamed(end);
            tell(result.news);
            if (!result.isRenamed && isSameName(folder, newName)) // Only the capitals differ.
                static_cast<void>(list.renameFolder(newName, folder));
            else if (!result.isRenamed) // Two places can each have this folder, and one of them a new one now.
                list.putFolder(folder);
            for (const auto& [sound, id] : result.sounds)
                showAs(sound, id);
            if (result.isRenamed)
                return;
            list.removeFolderIfEmpty(newName);
            changes.sendChangeMessage();
            ask(questions::folderNotRenamed(toText(folder), result.isRenamed.error()), {});
        });
    return Done{};
}

// One by one, for a folder that stays on the disk. When the app stops in between, some sounds are in each of the two.
template <typename Content>
Status OwnPresetsOnDiskOf<Content>::moveAll(const std::string& folder, const std::string& newName)
{
    if (isSameName(folder, newName))
        return Done{};
    if (auto made = makeFolder(shownFolderName(newName, words).toStdString(), folder); !made)
        return made;
    const auto together = std::make_shared<Staying>();
    for (const auto& id : list.soundsIn(folder))
        if (auto moved = move(list.find(id)->number, {id.name, newName}, together); !moved)
            return moved;
    removeEmptyFolder(folder, together);
    return Done{};
}

template <typename Content>
Status OwnPresetsOnDiskOf<Content>::removeFolder(const std::string& folder)
{
    if (!isRead)
        return stillReading(words.noun);
    const auto together = std::make_shared<Staying>();
    changeFiles( // Before the first sound goes.
        0, [this, folder, together] { return together->mayGo = files->mayRemoveFolder(folder); }, [](const Status&) {});
    for (const auto& id : list.soundsIn(folder))
        if (auto removed = remove(id, together); !removed)
            return removed;
    removeEmptyFolder(folder, together);
    return Done{};
}

// Once all its sounds have gone. Those that could not go are in `together` by then.
template <typename Content>
void OwnPresetsOnDiskOf<Content>::removeEmptyFolder(const std::string& folder, const Together& together)
{
    const auto shown = shownFolderName(folder, words);
    list.removeFolderIfEmpty(folder);
    changeFiles(
        0, [this, folder] { return staysOnDisk<Content>(folder) ? Status{Done{}} : files->removeFolder(folder); },
        [this, folder, shown, together](const Status& isGone) {
            if (together->why)
                ask(questions::soundsStay(shown, together->sounds, *together->why, words), {});
            if (isGone)
                return;
            list.putFolder(folder);
            changes.sendChangeMessage();
            if (!together->why)
                ask(questions::folderNotDeleted(shown, isGone.error(), words), {});
        });
}

template <typename Content>
Status OwnPresetsOnDiskOf<Content>::save(OwnPreset preset)
{
    if (!isRead || refreshing || refreshAgain)
        return stillReading(words.noun);
    const auto id = preset.id();
    if (auto isNew = list.save(std::move(preset)); !isNew)
        return isNew;
    const auto number = list.find(id)->number;
    changesRunning.insert(number);
    firstSaveWaiting.insert(number);
    lookBeforeNewFile([this, number, stillThere = std::weak_ptr{alive}] {
        const auto lives = stillThere.lock();
        if (!lives || !*lives)
            return;
        firstSaveWaiting.erase(number);
        if (const auto waiting = changesRunning.find(number); waiting != changesRunning.end())
            changesRunning.erase(waiting);
        if (const auto* now = list.find(number))
            write(*now);
        const auto later = heldChanges.find(number);
        if (later == heldChanges.end())
            return;
        auto changes = std::move(later->second);
        heldChanges.erase(later);
        for (auto& change : changes)
            change();
    });
    return Done{};
}

template <typename Content>
Status OwnPresetsOnDiskOf<Content>::replace(OwnPresetNumber sound, OwnPreset preset)
{
    if (!isRead || refreshing || refreshAgain)
        return stillReading(words.noun);
    if (auto isReplaced = list.replace(sound, std::move(preset)); !isReplaced)
        return isReplaced;
    write(*list.find(sound));
    return Done{};
}

template <typename Content>
void OwnPresetsOnDiskOf<Content>::write(const OwnPreset& preset)
{
    changeFiles(
        preset.number, [this, preset] { return files->save(preset); },
        [this, preset](const Saved& saved) { showWritten(preset, saved); });
}

template <typename Content>
void OwnPresetsOnDiskOf<Content>::showWritten(const OwnPreset& preset, const Saved& saved)
{
    const auto& end = saved.sound.end;
    rememberEnd(preset, end);
    if (end.saved)
        fileWasSaved(end);
    showAs(preset.number, saved.id);
    if (saved.newNameWasTaken)
        ask(questions::soundGotOtherName(toText(preset.sound.name), toText(saved.id.name), words), {});
    if (!end.saved && end.finished && !isFinishing) // Or else finish() asks about it.
        ask(questions::soundNotSaved(toText(saved.id.name), end.error, words), {});
    tellAboutFilesOf(end);
    tell(saved.news);
}

// The list shows the sound at once, as with every change, and goes back when nothing was written.
template <typename Content>
void OwnPresetsOnDiskOf<Content>::saveOver(OwnPresetNumber sound, OwnPreset preset,
                                           std::function<void(const SavedOver&)> then)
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
                ask(questions::soundNotSavedOver(toText(wanted.sound.name), end.error, words), {});
                tellAboutFilesOf(end);
                tell(answer.saved.news);
                return then({SavedOver::End::failed});
            }
            showWritten(wanted, answer.saved);
            then({end.saved ? SavedOver::End::saved : SavedOver::End::failed});
        });
}

// Behind its last save, because the files follow one after the other.
template <typename Content>
void OwnPresetsOnDiskOf<Content>::whenSaved(OwnPresetNumber sound, std::function<void(const OwnPresetId&)> then)
{
    background.run([] { return true; },
                   [this, sound, then = std::move(then)](bool) {
                       if (const auto* saved = list.find(sound); saved != nullptr && !isNotSaved(sound))
                           then(saved->id());
                   });
}

template <typename Content>
void OwnPresetsOnDiskOf<Content>::takeBack(const OwnPreset& before)
{
    const auto* now = list.find(before.number);
    if (now == nullptr || changesRunning.contains(before.number))
        return; // Somebody has renamed, moved or deleted it since then, or saved it once more.
    // The list before this Save may already show another Save that failed while this one was queued.
    const auto unsaved = std::ranges::find_if(notSaved, [&](const NotSaved& one) {
        return one.preset.number == before.number;
    });
    auto earlier = unsaved == notSaved.end() ? before : unsaved->preset;
    const auto isItsFolder = [&](const std::string& folder) { return isSameName(folder, before.folder); };
    if (std::ranges::none_of(list.folders(), isItsFolder)) // Somebody has given it another name since then.
        earlier.folder = now->folder;
    list.put(std::move(earlier));
    changes.sendChangeMessage();
}

template <typename Content>
Status OwnPresetsOnDiskOf<Content>::move(OwnPresetNumber sound, const OwnPresetId& to)
{
    return move(sound, to, nullptr);
}

template <typename Content>
Status OwnPresetsOnDiskOf<Content>::move(OwnPresetNumber sound, const OwnPresetId& to, const Together& together)
{
    if (!isRead)
        return stillReading(words.noun);
    const auto* found = list.find(sound);
    const auto before = found != nullptr ? found->id() : OwnPresetId{};
    if (auto isMoved = list.move(sound, to); !isMoved)
        return isMoved;
    const auto moved = *list.find(sound);
    if (moved.sound.name != before.name) { // The name is in the file too, so it takes a new one.
        renameFile(before, moved);
        return Done{};
    }
    if (moved.folder == before.folder)
        return Done{};
    oldNames.emplace(sound, before);
    changeFiles(
        sound, [this, moved] { return files->move(moved); },
        [this, moved, before, together](const MovedOnDisk& result) {
            if (result.saved)
                return showWritten(moved, *result.saved);
            tell(result.news);
            showAs(moved.number, result.id);
            if (result.end.renamed)
                return fileWasRenamed(result.end);
            if (!together) {
                ask(questions::soundNotMoved(before, moved.folder, result.end.error, words), {});
                return;
            }
            together->sounds.add(toText(before.name));
            together->why = together->why.value_or(result.end.error);
        });
    return Done{};
}

template <typename Content>
Status OwnPresetsOnDiskOf<Content>::rename(const OwnPresetId& id, const std::string& newName)
{
    if (!isRead)
        return stillReading(words.noun);
    if (auto renamed = list.rename(id, newName); !renamed)
        return renamed;
    renameFile(id, *list.find(OwnPresetId{newName, id.folder}));
    return Done{};
}

// The list has the new name already, and perhaps another folder.
template <typename Content>
void OwnPresetsOnDiskOf<Content>::renameFile(const OwnPresetId& id, const OwnPreset& renamed)
{
    const auto lateOne = numberForLateRename(renamed);
    oldNames.emplace(renamed.number, id);
    const auto work = [this, id, renamed, lateOne] { return files->rename(renamed, id, lateOne); };
    changeFiles(renamed.number, work, [this, id, renamed](const Saved& saved) {
        const auto& end = saved.sound.end;
        if (saved.sound.oldOneStays)
            ask(questions::oldSoundStays(toText(id.name), toText(renamed.sound.name), words), {});
        tellAboutFilesOf(end);
        tell(saved.news);
        if (end.saved) {
            rememberEnd(renamed, end);
            if (saved.oldFile)
                fileIsGone(*saved.oldFile);
            fileWasSaved(end);
        } else if (!end.finished) {
            auto late = renamed;
            late.number = saved.lateOne;
            lateRenames.insert_or_assign(end.note, LateRename{late, renamed.number});
            if (saved.lateOne == renamed.number && isNotSaved(renamed.number)) // Its new settings come with the name.
                rememberEnd(renamed, end);
        }
        showAs(renamed.number, saved.id);
        if (saved.earlierTry) {
            list.put(*saved.earlierTry);
            changes.sendChangeMessage();
        }
        if (!end.saved)
            ask(isSameName(id.folder, renamed.folder) ? questions::soundNotRenamed(id, end.error, words)
                                                      : questions::soundNotMoved(id, renamed.folder, end.error, words),
                {});
    });
}

// The same as for an earlier try with this name, so that its file goes when the new try works.
template <typename Content>
OwnPresetNumber OwnPresetsOnDiskOf<Content>::numberForLateRename(const OwnPreset& renamed)
{
    const auto earlier = std::ranges::find_if(lateRenames, [&](const auto& one) {
        const auto& [late, from] = one.second;
        return from == renamed.number && isSamePreset(late.id(), renamed.id());
    });
    return earlier == lateRenames.end() ? list.newNumber() : earlier->second.renamed.number;
}

template <typename Content>
Status OwnPresetsOnDiskOf<Content>::remove(const OwnPresetId& id)
{
    return remove(id, nullptr);
}

template <typename Content>
Status OwnPresetsOnDiskOf<Content>::remove(const OwnPresetId& id, const Together& together)
{
    if (!isRead)
        return stillReading(words.noun);
    const auto* found = list.find(id);
    const auto removed = found != nullptr ? *found : OwnPreset{};
    if (auto isGone = list.remove(id); !isGone)
        return isGone;
    oldNames.emplace(removed.number, id);
    changeFiles(
        removed.number,
        [this, removed, together] { return files->remove(removed, together ? together->mayGo : Status{Done{}}); },
        [this, removed, together](const auto& result) {
            const auto& isGone = result.isGone;
            tell(result.news);
            if (isGone) {
                if (result.file)
                    fileIsGone(*result.file);
                std::erase_if(notSaved, [&](const NotSaved& one) { return one.preset.number == removed.number; });
                return;
            }
            auto still = removed;
            still.sound.name = result.id.name;
            still.folder = result.id.folder;
            list.put(still);
            changes.sendChangeMessage();
            if (!together) {
                ask(questions::soundNotDeleted(still.id(), isGone.error(), words), {});
                return;
            }
            together->sounds.add(toText(still.sound.name));
            together->why = together->why.value_or(isGone.error());
        });
    return Done{};
}

template <typename Content>
Status OwnPresetsOnDiskOf<Content>::mayTake(const OwnPresetId& id, OwnPresetNumber sound)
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

template <typename Content>
void OwnPresetsOnDiskOf<Content>::lookForNew()
{
    background.run([this] { return files->findNew(); }, [this](const NewOnDisk& found) { addToList(found); });
}

template <typename Content>
void OwnPresetsOnDiskOf<Content>::refreshFromDisk()
{
    if (isFinishing)
        return;
    refreshAgain = refreshing || !changesRunning.empty();
    if (refreshAgain)
        return;
    refreshing = true;
    std::set<OwnPresetNumber> unsaved;
    for (const auto& own : onlyInList())
        unsaved.insert(own.number);
    background.run(
        [this, folders = list.folders(), unsaved] { return files->changesOutside(folders, unsaved); },
        [this](const NewOnDisk& found) {
            refreshing = false;
            // A write or another scan may have started while the drive was answering.
            if (refreshAgain || !changesRunning.empty() || background.isRunning())
                return refreshFromDisk();
            addToList(found);
        });
}

template <typename Content>
void OwnPresetsOnDiskOf<Content>::newFilesGoTo(const juce::File& chosen)
{
    background.run([this, folder = chosen == juce::File{} ? std::filesystem::path{}
                                                          : pathTo(chosen)] { return files->useFolder(folder); },
                   [this](const NewOnDisk& found) {
                       addToList(found);
                       if (!found.opened.isEmpty() || !found.unreadable.empty())
                           tellAboutUnreadable(found, toldChosenSoundsSetting);
                   });
}

template <typename Content>
void OwnPresetsOnDiskOf<Content>::addToList(const NewOnDisk& found)
{
    const auto foldersBefore = list.folders();
    for (const auto number : found.retired)
        if (const auto* old = list.find(number))
            static_cast<void>(list.remove(old->id()));
    for (const auto& folder : found.missingFolders)
        list.removeFolderIfEmpty(folder);
    for (const auto& folder : found.folders)
        if (!folder.empty()) // Custom 1 comes back with a sound in it, and not alone.
            list.putFolder(folder);
    if (list.folders() != foldersBefore)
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
    rememberCustom1();
    if (numbered.empty() && found.retired.empty())
        return;
    changes.sendChangeMessage();
    background.run([this, numbered, retired = found.retired] { return files->add(numbered, retired), true; }, [](bool) {});
}

// Closing the app

template <typename Content>
void OwnPresetsOnDiskOf<Content>::finish(std::function<void(bool)> then)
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
                       ask(questions::soundsWouldBeLost(names, notSaved.back().end.error, words),
                           {tryAgain, [then] { then(false); }, closeAnyway});
                   });
}

template <typename Content>
bool OwnPresetsOnDiskOf<Content>::areFinished() const
{
    return changesRunning.empty() &&
           std::ranges::equal(onlyInList(), agreedToLose, [](const OwnPreset& now, const OwnPreset& then) {
               return now.folder == then.folder && now.sound == then.sound;
           });
}

template <typename Content>
void OwnPresetsOnDiskOf<Content>::rememberEnd(const OwnPreset& preset, const SaveEnd& end)
{
    std::erase_if(notSaved, [&](const NotSaved& other) { return other.preset.number == preset.number; });
    if (!end.saved)
        notSaved.push_back({preset, end});
}

template <typename Content>
bool OwnPresetsOnDiskOf<Content>::isNotSaved(OwnPresetNumber sound) const
{
    return std::ranges::any_of(notSaved, [&](const NotSaved& one) { return one.preset.number == sound; });
}

template <typename Content>
std::vector<OwnPresetOf<Content>> OwnPresetsOnDiskOf<Content>::onlyInList() const
{
    std::vector<OwnPreset> found;
    std::ranges::copy_if(all(), std::back_inserter(found),
                         [this](const OwnPreset& own) { return isNotSaved(own.number); });
    return found;
}

// What saving has left

template <typename Content>
void OwnPresetsOnDiskOf<Content>::timerCallback()
{
    if (!background.isRunning()) // A slow drive must not collect a queue of these.
        background.run([this] { return files->settle(); }, [this](const std::vector<SaveEnd>& news) { tell(news); });
}

template <typename Content>
void OwnPresetsOnDiskOf<Content>::tell(const std::vector<SaveEnd>& news)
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

// The list calls a sound what the disk calls it, and has it in the same folder. The answer to its last change decides.
template <typename Content>
void OwnPresetsOnDiskOf<Content>::showAs(OwnPresetNumber sound, const OwnPresetId& onDisk)
{
    const auto* own = list.find(sound);
    if (own == nullptr || changesRunning.contains(sound) ||
        (own->sound.name == onDisk.name && isSameName(own->folder, onDisk.folder)))
        return;
    auto named = *own;
    named.sound.name = onDisk.name;
    named.folder = onDisk.folder;
    list.put(named);
    changes.sendChangeMessage();
}

// The list has gone back to the old name, and now there is a file with the new one too.
template <typename Content>
void OwnPresetsOnDiskOf<Content>::showLateRename(const SaveEnd& end)
{
    const auto late = lateRenames.find(end.note);
    if (late == lateRenames.end() || (!end.saved && !end.finished))
        return;
    const auto& [renamed, from] = late->second;
    const auto* sameName = list.find(renamed.id());
    if (end.saved && renamed.number == from)
        showAs(from, renamed.id());
    else if (end.saved && (sameName == nullptr || sameName->number != from)) { // Or else it is being renamed again.
        list.put(renamed);
        changes.sendChangeMessage();
    }
    lateRenames.erase(late);
}

// Nobody tells how it ended when the person gave it up, or when its sound was changed again.
template <typename Content>
void OwnPresetsOnDiskOf<Content>::lookAfterLateRename(OwnPresetNumber lateOne)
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

template <typename Content>
void OwnPresetsOnDiskOf<Content>::tellAboutFilesOf(const SaveEnd& end)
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
template <typename Content>
juce::StringArray OwnPresetsOnDiskOf<Content>::toldSoFar(const Opened& found, const juce::String& setting) const
{
    if (settings.containsKey(setting + endOfSettings) || setting == toldChosenSoundsSetting)
        return juce::StringArray::fromLines(settings.getValue(setting + endOfSettings));
    auto older = juce::StringArray::fromLines(settings.getValue(olderToldSoundsSetting + endOfSettings));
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
template <typename Content>
void OwnPresetsOnDiskOf<Content>::tellAboutUnreadable(const Opened& found, const juce::String& setting)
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
    settings.setValue(setting + endOfSettings, toKeep.joinIntoString("\n"));
    if (!news.isEmpty())
        ask(questions::soundsNotOpened(news, words), {});
}

template class OwnPresetsOnDiskOf<Instrument>;
template class OwnPresetsOnDiskOf<NamedEffect>;

} // namespace iconsequence
