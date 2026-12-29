#pragma once

#include "EffectPresets.h"
#include "../controls/ButtonShelf.h"

namespace iconsequence::mixer {

// Every preset for one kind of effect: a list of folders, beside it the presets in the open one, and at the right the
// buttons, all in the same places as in the list of sounds. It stands in the place of the effects. A press on a preset
// puts it into the effect, and the list stays open to try another.
class EffectPresetList final : public juce::Component {
public:
    EffectPresetList();

    std::function<void(const EffectPreset&)> onChoose = [](const EffectPreset&) {};
    std::function<void()> onDone = [] {};

    void show(int place, const Effect&, const PresetInUse&); // The place counts from 0, and has an effect.

    void resized() override;

private:
    class PresetButton;

    juce::Label heading;
    juce::TextButton done{"Back to the pedals"};
    ButtonShelf folders, presets;
    const EffectPreset* shownInUse = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectPresetList)
};

} // namespace iconsequence::mixer
