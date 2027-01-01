#pragma once

#include "OwnPresets.h"

#include <variant>

namespace iconsequence {

// One of the folders that a person can open in the list of sounds.
struct SoundFolder {
    enum class Kind { song, defaults, own };

    Kind kind = Kind::defaults;
    std::string name = {}; // A factory family, or the folder from OwnPresetId.

    juce::String shownName(const OwnWords& = wordsForSounds) const;
    bool operator==(const SoundFolder&) const = default;
};

// Which sound of the list, whatever it is called by now: one of the person's own by its number, one that the song keeps
// by its identity. All built-in ones are 0, because their names tell them apart. Only good until the app closes.
using SoundId = std::variant<OwnPresetNumber, Identity>;

// What a line for a name has to know about the list that the name is for. The list can also have presets for effects.
// Where the names here say sound, they mean either.
class NamesInList {
public:
    static constexpr int longestName = longestInstrumentName;

    virtual ~NamesInList() = default;

    virtual const OwnWords& words() const { return wordsForSounds; }
    virtual juce::String noun() const { return words().noun; } // What messages call one of them.
    // Whether the person's own ones are still there the next time the app starts.
    virtual bool areKeptForNextTime() const = 0;
    // What the person has to know when they are not.
    virtual juce::String whatIsLost() const
    {
        return "For now, your own " + noun() + "s are gone when the app closes. The song keeps the ones it uses.";
    }
    virtual std::vector<SoundFolder> folders() const = 0; // In the order of the list.
    // The one that a new sound with this name would replace in this folder.
    virtual std::optional<SoundId> soundNamed(const juce::String& name, const SoundFolder&) const = 0;

    // Says why the person cannot give a sound this name in any folder, or nothing when they can.
    static std::optional<juce::String> problemWithName(const juce::String& name);
    // The same for this name in this folder.
    virtual std::optional<juce::String> problemWithNameIn(const SoundFolder&, const juce::String& name) const
    {
        return problemWithName(name);
    }
    // The same for a new folder, or for an old one that gets this name. It is the name on the disk too, and that has to
    // work on every system.
    std::optional<juce::String> problemWithFolderName(const juce::String& name,
                                                      const std::optional<std::string>& old = {}) const;

    bool hasOwnFolder(const std::string& name) const;
    juce::String suggestFolderName() const; // Such as "Custom 2".
    juce::String shownName(const SoundFolder& folder) const { return folder.shownName(words()); }

private:
    // For a name that no other folder has, but that the app needs itself.
    virtual std::optional<juce::String> whyNoFolderCalled(const std::string&) const { return std::nullopt; }
    bool hasFolder(const juce::String& shownName) const;
};

} // namespace iconsequence
