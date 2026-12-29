#pragma once

#include "OwnWaves.h"
#include "SongSounds.h"

#include <variant>

namespace iconsequence {

// One of the folders that a person can open in the list of sounds.
struct SoundFolder {
    enum class Kind { song, defaults, own };

    Kind kind = Kind::defaults;
    std::string name = {}; // Of an own one, as in OwnPresetId.

    juce::String shownName() const;
    bool operator==(const SoundFolder&) const = default;
};

// Which sound of the list, whatever it is called by now: one of the person's own by its number, one that the song keeps
// by its identity. All built-in ones are 0, because their names tell them apart. Only good until the app closes.
using SoundId = std::variant<OwnPresetNumber, Identity>;

// Every sound a person can start from: those that the song keeps, then the built-in ones in their own order, then the
// person's own, folder by folder.
// Or the same for the waves. The own ones are all in one folder, and the song has no list of them.
class PresetList {
public:
    PresetList(const std::vector<Preset>& builtIn, OwnPresets&, AppContext&);
    static PresetList ofWaves(OwnPresets&);

    static constexpr int longestName = longestInstrumentName;

    struct Entry {
        const Instrument* sound; // Never null. Good until the song or the person's own presets change.
        std::string_view purpose;
        SoundFolder folder;
        SoundId id = {};

        bool isBuiltIn() const { return folder.kind == SoundFolder::Kind::defaults; }
        bool isOwn() const { return folder.kind == SoundFolder::Kind::own; }
        OwnPresetId ownId() const { return {sound->name, folder.name}; }
    };

    // What messages call one of them.
    juce::String noun() const { return isOfWaves() ? "wave" : "sound"; }

    std::vector<Entry> all() const;
    // In the order of the list. The one of the song comes first. The folder of the waves is there only when a sound is
    // in it too.
    std::vector<SoundFolder> folders() const;
    bool hasOwnFolder(const std::string& name) const;
    std::vector<Entry> soundsIn(const SoundFolder&) const;
    // More than one when several folders have a sound with this name.
    std::vector<Entry> allNamed(const std::string& name) const;
    // The person's own one with this name in this folder, or 0.
    OwnPresetNumber ownNumber(const OwnPresetId&) const;
    std::optional<Entry> numbered(OwnPresetNumber) const;
    // The one that a new sound with this name would replace in this folder.
    std::optional<SoundId> soundNamed(const juce::String& name, const SoundFolder&) const;

    // Says why the person cannot give a sound this name in any folder, or nothing when they can.
    static std::optional<juce::String> problemWithName(const juce::String& name);
    // The same for this name in this folder. A sound and a wave never take each other's place, although both are files
    // in there. The built-in waves keep their names, because the list of waves shows no folders.
    std::optional<juce::String> problemWith(const OwnPresetId&) const;
    // The same for a new folder, or for an old one that gets this name. It is the name on the disk too, and that has to
    // work on every system.
    std::optional<juce::String> problemWithFolderName(const juce::String& name,
                                                      const std::optional<std::string>& old = {}) const;

    // The name to begin with when this sound is saved in this folder. One of Defaults always gets a number, such as
    // "Kick 1", so that people know their own version from it. Any other keeps its name, and gets the next number when
    // that folder has the name already, also when it is this very sound. So one is replaced only when somebody types
    // its name.
    juce::String suggestName(const Entry&, const SoundFolder&) const;
    juce::String suggestFolderName() const; // Such as "Custom 2".

    OwnPresets& own() { return ownPresets; }
    const OwnPresets& own() const { return ownPresets; }
    // Only of a list of sounds.
    SongSounds& inSong() { return *songSounds; }
    const SongSounds& inSong() const { return *songSounds; }

private:
    PresetList(const std::vector<Preset>& builtIn, OwnPresets&);

    bool isOfWaves() const { return !songSounds; }
    bool isOneOfThese(const OwnPreset& own) const { return (ownWaveIn(own) != nullptr) == isOfWaves(); }
    bool hasFolder(const juce::String& shownName) const;

    const std::vector<Preset>& builtInPresets;
    OwnPresets& ownPresets;
    std::optional<SongSounds> songSounds; // Only in a list of sounds.
};

} // namespace iconsequence
