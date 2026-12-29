#pragma once

#include "../synth/OpenInstrument.h"
#include "EffectPresets.h"
#include "EffectShelf.h"

namespace iconsequence::mixer {

// The effect that somebody touched last in the rack on the shelf, for the song in view, and the presets for it.
// OpenInstrument does the same for a sound. The names in the list are those for its kind of effect.
class OpenEffect final : public NamesInList {
public:
    OpenEffect(AppContext&, ShelfPositions&);

    void showRack(Rack shown) { rack = shown; } // Call it whenever the shelf has another one.
    int place() const;                          // As in PlaceOfEffect.h.
    const Effect& effect() const;               // As the song has it, whatever a note lets be heard.
    bool isThere() const { return kindOf(effect()) != nullptr; }

    // What somebody began to do for this effect must not go to another one.
    struct At {
        Identity song;
        int place;
        size_t kind;

        bool operator==(const At&) const = default;
    };
    At here() const { return {editor.song().identity.value, place(), effect().index()}; }

    EffectPresets presets() const { return {own, effect()}; }
    PresetInUse inUse() const;
    void rememberInUse(); // For inUse() after a slider has moved.

    // Does nothing when the effect has this one already. Tells the person when a newer version made it.
    void choose(const EffectPreset&);
    void chooseNext(const SoundFolder&, int direction);

    using SaveAnswer = OpenInstrument::SaveAnswer;
    // Keeps the settings in the own preset that somebody picked or saved for this effect, without a question. All else
    // needs a name: a preset of Defaults, one that nobody has picked since the song was opened, and one that something
    // else has changed. The answer can come later.
    void save(const std::function<void(const SaveAnswer&)>& then);
    bool canSave() const; // Something has changed, or no list has these settings.
    juce::String suggestName(const SoundFolder&) const;
    // `toReplace` is the one with that name in there, when the person has agreed to lose it, or nothing for a new
    // preset. Refused when it is not so any more.
    Status saveAs(const juce::String& name, const SoundFolder&, const std::optional<SoundId>& toReplace = {});
    // For after saveAs(): says where the preset is as soon as it is kept there. Never when the drive fails, because the
    // person hears that.
    void whenSaved(const std::function<void(const juce::String& whereItIs)>& then);

    // For the preset in use, if it is an own one. No song needs its file, so all effects stay as they are.
    Status renamePreset(const juce::String& name);
    Status deletePreset();
    Status makeFolder(const juce::String& name);
    Status renameFolder(const std::string& folder, const juce::String& newName);
    Status deleteFolder(const std::string& folder); // With all presets in it.

    const OwnWords& words() const override { return wordsForPresets; }
    bool areKeptForNextTime() const override { return list().areKeptForNextTime(); }
    juce::String whatIsLost() const override { return "No folder for presets. They are gone when RibBit closes."; }
    std::vector<SoundFolder> folders() const override { return presets().folders(); }
    std::optional<SoundId> soundNamed(const juce::String& name, const SoundFolder&) const override;

private:
    OwnEffects::List& list() const { return own.of(effect()); }
    Status checkCanBeSaved() const;
    Status checkIsFree(const OwnPresetId&, OwnPresetNumber = 0) const; // 0 for a new preset.
    void saveOver(const EffectPreset&, const std::function<void(const SaveAnswer&)>& then);
    OwnEffects::List::OwnPreset presetFromHere(const OwnPresetId&) const;
    std::optional<OwnPresetNumber> ownInUse() const;
    void tellAboutFile(const EffectPreset&);

    const Editor& editor;
    Workspace& workspace;
    OwnEffects& own;
    ShelfPositions& positions;
    Rack rack = Rack::tracks; // Not asked of the shelf, which comes later than the row with the names.
};

} // namespace iconsequence::mixer
