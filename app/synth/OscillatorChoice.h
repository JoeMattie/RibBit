#pragma once

#include "OpenInstrument.h"

namespace iconsequence {

// Picks which of the four oscillators the controls beside it show. It also switches that one on and off, lets it be
// heard alone, and gives it all settings of another one.
class OscillatorChoice final : public juce::Component {
public:
    explicit OscillatorChoice(OpenInstrument&);
    ~OscillatorChoice() override;

    // Right before the controls show something else, so that what is held or typed there still counts for the old one.
    std::function<void()> onLeave = [] {};
    // The controls show another oscillator now. The song has not changed, so nothing else tells.
    std::function<void()> onOpen = [] {};
    // Right before the values of an oscillator leave the automation note, so that a typed number still goes into it.
    std::function<void()> beforeTakeOut = [] {};

    // Call when the song or the open instrument changed.
    void refresh();
    // Call when automation may have changed a wave, up to once per screen refresh.
    void followHeard();

    void resized() override;

private:
    class NumberButton;
    class OnButton;

    void open(int oscillator);
    bool takeOutOfNote(int oscillator);
    void openCopyMenu();
    std::vector<int> othersThatAreOn() const;

    OpenInstrument& instrument;
    juce::OwnedArray<NumberButton> numbers;
    std::unique_ptr<OnButton> onOff;
    juce::TextButton solo{"Solo"};
    juce::TextButton copyFrom{"Copy from..."};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OscillatorChoice)
};

} // namespace iconsequence
