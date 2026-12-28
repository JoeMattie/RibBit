#pragma once

#include "OwnWaves.h"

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
// Or the same for the waves, which are all in one folder.
class PresetList {
public:
    enum class Of { sounds, waves };

    PresetList(const std::vector<Preset>& builtIn, OwnPresets&, Of = Of::sounds);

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

    // What messages call one of them.
    juce::String noun() const { return kind == Of::waves ? "wave" : "sound"; }

    std::vector<Entry> all() const;
    // In the order of the list. Defaults come first. The folder of the waves is there only when a sound is in it too.
    std::vector<SoundFolder> folders() const;
    bool hasOwnFolder(const std::string& name) const;
    std::vector<Entry> soundsIn(const SoundFolder&) const;
    // More than one when several folders have a sound with this name.
    std::vector<Entry> allNamed(const std::string& name) const;
    // The person's own one with this name in this folder, or 0.
    OwnPresetNumber ownNumber(const OwnPresetId&) const;
    std::optional<Entry> numbered(OwnPresetNumber) const;
    // Where sounds go when nobody has said where: the first own folder, which is Custom 1 as long as that is there.
    std::string usualFolder() const;

    // Says why the person cannot give a sound this name in any folder, or nothing when they can.
    static std::optional<juce::String> problemWithName(const juce::String& name);
    // The same for this name in this folder. A sound and a wave never take each other's place, although both are files
    // in there. The built-in waves keep their names, because the list of waves shows no folders.
    std::optional<juce::String> problemWith(const OwnPresetId&) const;
    // The same for a new folder, or for an old one that gets this name. It is the name on the disk too, and that has to
    // work on every system.
    std::optional<juce::String> problemWithFolderName(const juce::String& name,
                                                      const std::optional<std::string>& old = {}) const;

    // The name to begin with when this sound is saved in one of the person's folders. One of Defaults always gets a
    // number, such as "Kick 1", so that people know their own version from it. Any other keeps its name, and gets a
    // number only when that name belongs to another sound there.
    juce::String suggestName(const Entry&, const std::string& folder) const;
    juce::String suggestFolderName() const; // Such as "Custom 2".

    OwnPresets& own() { return ownPresets; }
    const OwnPresets& own() const { return ownPresets; }

private:
    bool isOneOfThese(const OwnPreset& own) const { return (ownWaveIn(own) != nullptr) == (kind == Of::waves); }
    bool hasFolder(const juce::String& shownName) const;

    const std::vector<Preset>& builtInPresets;
    OwnPresets& ownPresets;
    const Of kind;
};

} // namespace iconsequence
