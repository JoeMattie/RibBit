#pragma once

#include "OwnPresets.h"
#include "SongSounds.h"
#include "synth/instruments/Presets.h"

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
class PresetList {
public:
    PresetList(const std::vector<Preset>& builtIn, OwnPresets&, AppContext&);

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

    std::vector<Entry> all() const;
    std::vector<SoundFolder> folders() const; // In the order of the list. The one of the song comes first.
    bool hasOwnFolder(const std::string& name) const;
    std::vector<Entry> soundsIn(const SoundFolder&) const;
    // More than one when several folders have a sound with this name.
    std::vector<Entry> allNamed(const std::string& name) const;
    // The person's own sound with this name in this folder, or 0.
    OwnPresetNumber ownNumber(const OwnPresetId&) const;
    // The one that a new sound with this name would replace in this folder.
    std::optional<SoundId> soundNamed(const juce::String& name, const SoundFolder&) const;

    // Says why the person cannot give a sound this name in any folder, or nothing when they can.
    static std::optional<juce::String> problemWithName(const juce::String& name);
    // The same for a new folder. It gets this name on the disk too, and that has to work on every system.
    std::optional<juce::String> problemWithFolderName(const juce::String& name) const;

    // The name to begin with when this sound is saved in this folder. One of Defaults always gets a number, such as
    // "Kick 1", so that people know their own version from it. Any other keeps its name, and gets a number only when
    // that name belongs to another sound there. In the song, a version of a sound that is there gets the next number.
    juce::String suggestName(const Entry&, const SoundFolder&) const;
    juce::String suggestFolderName() const; // Such as "Custom 2".

    OwnPresets& own() { return ownPresets; }
    const OwnPresets& own() const { return ownPresets; }
    SongSounds& inSong() { return songSounds; }
    const SongSounds& inSong() const { return songSounds; }

private:
    bool hasFolder(const juce::String& shownName) const;

    const std::vector<Preset>& builtInPresets;
    OwnPresets& ownPresets;
    SongSounds songSounds;
};

} // namespace iconsequence
