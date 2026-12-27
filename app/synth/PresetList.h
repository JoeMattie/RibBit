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
    std::vector<Entry> soundsIn(const SoundFolder&) const;
    // More than one when several of the person's folders have a sound with this name.
    std::vector<Entry> allNamed(const std::string& name) const;
    // Which of the person's own sounds have this name.
    std::vector<OwnPresetNumber> ownNamed(const std::string& name) const;

    // Says why the person cannot give a sound this name, or nothing when they can. Built-in presets never
    // change, so their names are taken. The person's own may be used again, which replaces that preset.
    std::optional<juce::String> problemWithName(const juce::String& name) const;

    // A free name close to this one, such as "Kick 2".
    juce::String suggestName(const std::string& name) const;

    OwnPresets& own() { return ownPresets; }
    const OwnPresets& own() const { return ownPresets; }

private:
    const std::vector<Preset>& builtInPresets;
    OwnPresets& ownPresets;
};

} // namespace iconsequence
