#pragma once

#include "../controls/DeliberatePress.h"
#include "OpenInstrument.h"

namespace iconsequence {

// The last button in the list of waves, with a plus sign.
class NewWaveButton final : public juce::Button {
public:
    NewWaveButton();

    void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;
};

// Deletes the person's own wave that the open oscillator plays, from the list and not from any sound. The first click
// asks. It is there only for such a wave.
class DeleteWaveButton final : public juce::TextButton, private juce::Timer {
public:
    explicit DeleteWaveButton(OpenInstrument&);

    // Call when the song or the waves changed.
    void refresh();

private:
    void askAbout(std::optional<OwnPresetNumber>);
    void timerCallback() override { askAbout(std::nullopt); }

    OpenInstrument& instrument;
    std::optional<OwnPresetNumber> waveToDelete; // While the question is open.
    DeliberatePress deleting{*this};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DeleteWaveButton)
};

} // namespace iconsequence
