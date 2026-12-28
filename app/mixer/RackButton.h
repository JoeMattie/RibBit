#pragma once

#include "../controls/RightClick.h"

namespace iconsequence::mixer {

// A button on the card of an effect that an automation note can change: On, Sync, or one of several choices. It only
// lights up or goes out when the song or the note says so.
class RackButton final : public WithRightClick<juce::TextButton> {
public:
    RackButton(const juce::String& text, const juce::String& explanation, bool isOneOfSeveral = false);

    // The automation note on the controls changes what this stands for. Of several choices, only the one that it
    // chooses gets the purple edge.
    void showInNote(bool);

    // Whether a hand holds the button down. This comes before the click.
    std::function<void(bool isHeld)> onHold = [](bool) {};

    void paintOverChildren(juce::Graphics&) override;

private:
    const juce::String explanation;
    const bool isChoice;
    bool isInNote = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RackButton)
};

} // namespace iconsequence::mixer
