#pragma once

#include "core/model/Instrument.h"
#include "core/support/Result.h"
#include "songfile/format/EffectText.h"
#include "songfile/format/ReadReport.h"

#include <cstdint>
#include <functional>
#include <string>
#include <type_traits>
#include <vector>

namespace iconsequence {

// What the texts for the person call the things in a list of own files.
struct OwnWords {
    const char* noun;
    const char* mainFolder;   // The folder of the list whose files lie in no folder of their own.
    const char* folderOfSong; // The list has one that is not on the disk, or this is empty.
    const char* folderOnDisk; // Where all of them lie.
    const char* user;         // Has the settings of one of them.
    const char* inSongs;      // Why a song does not need its file.
};

// The folder that each song has, in the list of sounds.
constexpr auto thisSong = "This song";

inline constexpr OwnWords wordsForSounds{.noun = "sound",
                                         .mainFolder = "Custom 1",
                                         .folderOfSong = thisSong,
                                         .folderOnDisk = "Sounds",
                                         .user = "instrument",
                                         .inSongs = "A sound that a song uses is saved with the song."};
inline constexpr OwnWords wordsForPresets{.noun = "preset",
                                          .mainFolder = "My presets",
                                          .folderOfSong = "",
                                          .folderOnDisk = "Effects",
                                          .user = "effect",
                                          .inSongs = "The settings of an effect are saved with the song."};

// The lists here are for sounds and for presets for effects. `Content` is an Instrument or a NamedEffect. Where the
// comments and names say sound, they mean either.
template <typename Content>
inline constexpr OwnWords ownWords = std::is_same_v<Content, Instrument> ? wordsForSounds : wordsForPresets;

// Which of the person's own sounds. Two folders may each have a sound with the same name.
struct OwnPresetId {
    std::string name;
    std::string folder = {}; // What it is called on the disk. Empty for Custom 1.
};

// What the person reads. Custom 1 has no name on the disk, because its sounds lie in the Sounds folder itself. One that
// somebody has called This song on the disk says that it is not the one of the song.
juce::String shownFolderName(const std::string& folder, const OwnWords& = wordsForSounds);
// The other way round. Somebody can have made a folder called Custom 1 by hand. The list shows its sounds with those
// that lie in no folder.
std::string folderNamed(const std::string& shownName, const OwnWords& = wordsForSounds);
// Such as “Kick” in Drums, because another folder can have a sound with this name, and that one can be on the screen.
juce::String nameWithFolder(const juce::String& name, const juce::String& shownFolder);
juce::String nameWithFolder(const OwnPresetId&, const OwnWords& = wordsForSounds);

// As on most disks: capitals do not count, and neither do other ways to write the same letter.
bool isSameName(const std::string&, const std::string&);
bool isSamePreset(const OwnPresetId&, const OwnPresetId&);

// Which one it is, whatever it is called by now. Only good until the app closes, so it is in no file.
using OwnPresetNumber = std::uint64_t;

template <typename Content>
struct OwnPresetOf {
    Content sound;
    std::string folder = {};
    ReadReport report = {};     // What opening its file says.
    OwnPresetNumber number = 0; // From the list, which gives them from 1.

    OwnPresetId id() const { return {sound.name, folder}; }
};
using OwnPreset = OwnPresetOf<Instrument>;

// How it ended when a sound should go over the one that is there, without a question.
struct SavedOver {
    enum class End { saved, failed, refused };
    End end;
    std::string why = {};    // When it was refused.
    bool isFileGone = false; // That was why, so nothing is lost when the person saves it again.
};

// The sounds a person saved with SAVE AS. The screen's thread is the only one that uses it.
//
// The callers have already checked a name with PresetList::problemWithName().
template <typename Content>
class OwnPresetsOf {
public:
    using OwnPreset = OwnPresetOf<Content>;

    virtual ~OwnPresetsOf() = default;
    virtual void refreshFromDisk() {}

    // In the order to show them. Do not keep the reference: the list can change with each message.
    virtual const std::vector<OwnPreset>& all() const = 0;
    // In the order to show them. They stay when they are empty. Custom 1 comes first. When somebody has renamed or
    // deleted it, it is not there until a sound is in it again or no other one is left for sounds.
    virtual std::vector<std::string> folders() const = 0;
    // The caller has already checked the name with PresetList::problemWithFolderName(), also for renameFolder().
    virtual Status makeFolder(const std::string& name) = 0;
    // With all sounds in it. Custom 1 and the folder of the waves stay on the disk, and their sounds go into a new
    // folder one by one. The waves stay where they are.
    virtual Status renameFolder(const std::string& folder, const std::string& newName) = 0;
    // Deletes the sounds in it too, but no wave.
    virtual Status removeFolder(const std::string& folder) = 0;

    // Keeps a new sound. Refused when one in that folder has its name.
    virtual Status save(OwnPreset) = 0;
    // Keeps this sound in place of that one, which the person has seen and agreed to lose.
    virtual Status replace(OwnPresetNumber, OwnPreset) = 0;
    // The same, but nobody was asked. So it is refused, and nothing changes, when the file is not the one that the list
    // knows: it is gone, something else has changed it, a newer version has written it, or it cannot be read. When the
    // drive fails, the person hears that from here. The answer can come later.
    virtual void saveOver(OwnPresetNumber, OwnPreset, std::function<void(const SavedOver&)> then) = 0;
    // Tells what this sound is called as soon as it is kept as it is now. Never when that fails: the person hears about
    // it from here.
    virtual void whenSaved(OwnPresetNumber, std::function<void(const OwnPresetId&)> then) = 0;
    virtual Status rename(const OwnPresetId&, const std::string& newName) = 0;
    virtual Status remove(const OwnPresetId&) = 0;
    // Into another folder of the list, and there it can have another name. Refused when a sound or a wave in there has
    // that name.
    virtual Status move(OwnPresetNumber, const OwnPresetId& to) = 0;
    // Whether a sound may get this name, or a new one with 0. Refused while the files can still have another sound
    // with it that the list does not show. The name could then go back to that one, and this one get another. Asking
    // makes the list look again, so the answer can be a different one a moment later.
    virtual Status mayTake(const OwnPresetId&, OwnPresetNumber) { return Done{}; }

    // Whether they are still there the next time the app starts. The page warns when they are not.
    virtual bool areKeptForNextTime() const = 0;

    // Tells its listeners, a moment later, when the list has changed without one of the calls above.
    juce::ChangeBroadcaster changes;
};
using OwnPresets = OwnPresetsOf<Instrument>;

// The first name that is free when this one is taken, such as "Kick 2". It counts on from a number at the end.
juce::String nextFreeName(const juce::String& name, const std::function<bool(const juce::String&)>& isTaken);

// Forgets everything when the app closes. For tests and checks, which leave the person's files alone.
template <typename Content>
class OwnPresetsInMemoryOf final : public OwnPresetsOf<Content> {
public:
    using OwnPreset = OwnPresetOf<Content>;

    const std::vector<OwnPreset>& all() const override { return presets; }
    std::vector<std::string> folders() const override;
    Status makeFolder(const std::string& name) override;
    Status renameFolder(const std::string& folder, const std::string& newName) override;
    Status removeFolder(const std::string& folder) override;
    Status save(OwnPreset) override;
    Status replace(OwnPresetNumber, OwnPreset) override;
    void saveOver(OwnPresetNumber, OwnPreset, std::function<void(const SavedOver&)> then) override;
    void whenSaved(OwnPresetNumber, std::function<void(const OwnPresetId&)> then) override;
    Status rename(const OwnPresetId&, const std::string& newName) override;
    Status remove(const OwnPresetId&) override;
    Status move(OwnPresetNumber, const OwnPresetId& to) override;
    bool areKeptForNextTime() const override { return false; }

    // For whoever keeps this list in step with files.
    const OwnPreset* find(OwnPresetNumber) const; // Null when it is not in the list. Good until the list changes.
    const OwnPreset* find(const OwnPresetId&) const;
    OwnPresetNumber newNumber() { return ++newestNumber; }
    // Puts a sound into the list under its number and its name. Another one with that name gets the next free one.
    void put(OwnPreset);
    // Folders whose names differ only in the case of the letters are one. Returns the name that is in the list.
    std::string putFolder(const std::string& name);
    void removeFolderIfEmpty(const std::string& name);
    // Which sounds go along when this folder gets another name or is deleted.
    std::vector<OwnPresetId> soundsIn(const std::string& folder) const;

private:
    void sortByName();
    void keepOneForSounds();

    std::vector<OwnPreset> presets;
    std::vector<std::string> folderNames{std::string{}};
    OwnPresetNumber newestNumber = 0;
};
using OwnPresetsInMemory = OwnPresetsInMemoryOf<Instrument>;
extern template class OwnPresetsInMemoryOf<Instrument>;
extern template class OwnPresetsInMemoryOf<NamedEffect>;

} // namespace iconsequence
