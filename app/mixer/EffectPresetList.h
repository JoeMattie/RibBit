#pragma once

#include "../synth/ListSide.h"
#include "OpenEffect.h"

namespace iconsequence::mixer {

// Every preset for one kind of effect: a list of folders, beside it the presets in the open one, and at the right the
// buttons, all in the same places as in the list of sounds. It stands in the place of the effects. A press on a preset
// puts it into the effect, and the list stays open to try another.
//
// It opens the folder of the preset that is in use, and again whenever that is another one. Rename and Delete are for
// what was pressed last: an own folder, or the preset that is in use.
class EffectPresetList final : public juce::Component {
public:
    explicit EffectPresetList(OpenEffect&);

    std::function<void()> onDone, onRename, onNewFolder;
    std::function<void(const std::string& folder)> onRenameFolder;
    std::function<void(const SoundFolder&)> onSaveInto; // For a preset that is being saved.
    std::function<void()> onChange;                     // The list has done something to the effect or its presets.

    // Only while there is an effect. While a preset is being saved, the list marks the folder that it goes into, and
    // only takes clicks on the folders that can have it.
    void refresh(const std::optional<SoundFolder>& folderToSaveIn = {});
    void choose(const SoundFolder&); // As a press on this folder does.
    void say(const juce::String& text) { side.say(text); }

    const SoundFolder& openFolder() const { return chosen; }

    void resized() override;

private:
    class FolderButton;
    class PresetButton;

    void showFolders();
    void showPresets(const PresetInUse&);
    std::optional<ListSide::Owned> inHand() const;
    Status deleteOwned(const ListSide::Owned&);

    OpenEffect& effect;
    ButtonShelf folders, presets;
    ListSide side;
    SoundFolder chosen;
    std::optional<SoundFolder> shown; // The one whose presets are on the buttons.
    std::optional<OpenEffect::At> shownFor;
    std::optional<SoundId> lastInUse;
    bool wasFolderPressed = false; // After the last preset.
    bool isSaving = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectPresetList)
};

} // namespace iconsequence::mixer
