#pragma once

#include "NamesInList.h"
#include "OwnWaves.h"
#include "SongSounds.h"
#include "synth/instruments/Factory.h"

namespace iconsequence {

// Every sound a person can start from: those that the song keeps, then the built-in ones in their own order, then the
// person's own, folder by folder.
// Or the same for the waves. The own ones are all in one folder, and the song has no list of them.
class PresetList final : public NamesInList {
public:
    PresetList(std::span<const FactoryFolder>, OwnPresets&, AppContext&);
    PresetList(const std::vector<Preset>& builtIn, OwnPresets&, AppContext&);
    bool hasFactoryFolders() const { return !families.empty(); }
    static PresetList ofWaves(OwnPresets&);

    struct Entry {
        const Instrument* sound; // Never null. Good until the song or the person's own presets change.
        std::string_view purpose;
        SoundFolder folder;
        SoundId id = {};

        bool isBuiltIn() const { return folder.kind == SoundFolder::Kind::defaults; }
        bool isOwn() const { return folder.kind == SoundFolder::Kind::own; }
        OwnPresetId ownId() const { return {sound->name, folder.name}; }
    };

    juce::String noun() const override { return isOfWaves() ? "wave" : NamesInList::noun(); }
    bool areKeptForNextTime() const override { return ownPresets.areKeptForNextTime(); }

    std::vector<Entry> all() const;
    // In the order of the list. The one of the song comes first. The folder of the waves is there only when a sound is
    // in it too.
    std::vector<SoundFolder> folders() const override;
    std::vector<Entry> soundsIn(const SoundFolder&) const;
    // More than one when several folders have a sound with this name.
    std::vector<Entry> allNamed(const std::string& name) const;
    // The person's own one with this name in this folder, or 0.
    OwnPresetNumber ownNumber(const OwnPresetId&) const;
    std::optional<Entry> numbered(OwnPresetNumber) const;
    std::optional<SoundId> soundNamed(const juce::String& name, const SoundFolder&) const override;

    std::optional<juce::String> problemWithNameIn(const SoundFolder&, const juce::String& name) const override;
    // The same in this own folder. A sound and a wave never take each other's place, although both are files in there.
    // The built-in waves keep their names, because the list of waves shows no folders.
    std::optional<juce::String> problemWith(const OwnPresetId&) const;

    // The name to begin with when this sound is saved in this folder. One of Defaults always gets a number, such as
    // "Kick 1", so that people know their own version from it. Any other keeps its name, and gets the next number when
    // that folder has the name already, also when it is this very sound. So one is replaced only when somebody types
    // its name.
    juce::String suggestName(const Entry&, const SoundFolder&) const;

    OwnPresets& own() { return ownPresets; }
    const OwnPresets& own() const { return ownPresets; }
    // Only of a list of sounds.
    SongSounds& inSong() { return *songSounds; }
    const SongSounds& inSong() const { return *songSounds; }

private:
    PresetList(const std::vector<Preset>& builtIn, OwnPresets&);

    bool isOfWaves() const { return !songSounds; }
    bool isOneOfThese(const OwnPreset& own) const { return (ownWaveIn(own) != nullptr) == isOfWaves(); }
    std::optional<juce::String> whyNoFolderCalled(const std::string&) const override;

    std::span<const Preset> builtInPresets;
    std::span<const FactoryFolder> families;
    OwnPresets& ownPresets;
    std::optional<SongSounds> songSounds; // Only in a list of sounds.
};

} // namespace iconsequence
