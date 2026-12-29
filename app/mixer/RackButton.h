#pragma once

#include "SwitchPlace.h"

namespace iconsequence::mixer {

// A button on the card of an effect that an automation note can change: On, Sync, or one of several choices. It only
// lights up or goes out when the song or the note says so.
class RackButton : public MeantSwitch<juce::TextButton, SwitchPlace> {
public:
    RackButton(const juce::String& text, const juce::String& explanation, bool isOneOfSeveral = false);

    void explain(const juce::String&);

    // The automation note on the controls changes what this stands for. Of several choices, only the one that it
    // chooses gets the purple edge.
    void showInNote(bool);
    bool isInNote() const { return isChangedByNote; }

    void paintOverChildren(juce::Graphics&) override;

protected:
    bool hasPurpleEdge() const { return isInNote() && (getToggleState() || !isChoice); }

private:
    void describe();

    juce::String explanation;
    const bool isChoice;
    bool isChangedByNote = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RackButton)
};

} // namespace iconsequence::mixer
