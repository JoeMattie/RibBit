#pragma once

#include "OwnPresets.h"
#include "synth/instruments/Presets.h"

namespace iconsequence {

// One of the folders that a person can open in the list of sounds.
struct SoundFolder {
    enum class Kind { defaults, own };

    Kind kind = Kind::defaults;
    std::string name = {}; // Of an own one, as in OwnPresetId.

    juce::String shownName() const;
    bool operator==(const SoundFolder&) const = default;
};

// Every sound a person can start from: the built-in ones in their own order, then the person's own, folder by folder.
class PresetList {
public:
    PresetList(const std::vector<Preset>& builtIn, OwnPresets&);

    static constexpr int longestName = longestInstrumentName;

    struct Entry {
        const Instrument* sound; // Never null. Good until the person's own presets change.
        std::string_view purpose;
        bool isOwn;
        std::string folder;         // Of the person's own ones.
        bool isNewer;               // Made with a newer version of the app, or with parts of one.
        OwnPresetNumber number = 0; // Of the person's own ones too.

        OwnPresetId id() const { return {sound->name, folder}; }
        SoundFolder place() const { return isOwn ? SoundFolder{SoundFolder::Kind::own, folder} : SoundFolder{}; }
    };

    std::vector<Entry> all() const;
    std::vector<SoundFolder> folders() const; // In the order of the list. Defaults come first.
    bool hasOwnFolder(const std::string& name) const;
    std::vector<Entry> soundsIn(const SoundFolder&) const;
    // More than one when several folders have a sound with this name.
    std::vector<Entry> allNamed(const std::string& name) const;
    // The person's own sound with this name in this folder, or 0.
    OwnPresetNumber ownNumber(const OwnPresetId&) const;

    // Says why the person cannot give a sound this name in any folder, or nothing when they can.
    static std::optional<juce::String> problemWithName(const juce::String& name);
    // The same for a new folder. It gets this name on the disk too, and that has to work on every system.
    std::optional<juce::String> problemWithFolderName(const juce::String& name) const;

    // The name to begin with when this sound is saved in one of the person's folders. One of Defaults always gets a
    // number, such as "Kick 1", so that people know their own version from it. Any other keeps its name, and gets a
    // number only when that name belongs to another sound there.
    juce::String suggestName(const Entry&, const std::string& folder) const;
    juce::String suggestFolderName() const; // Such as "Custom 2".

    OwnPresets& own() { return ownPresets; }
    const OwnPresets& own() const { return ownPresets; }

private:
    bool hasFolder(const juce::String& shownName) const;

    const std::vector<Preset>& builtInPresets;
    OwnPresets& ownPresets;
};

} // namespace iconsequence
