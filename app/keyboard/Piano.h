#pragma once

#include "../controls/HeldNotes.h"
#include "PianoLayout.h"

#include <map>

namespace iconsequence {

/// The keys themselves. Works with the mouse and with several fingers. Sliding plays each key it touches.
class Piano final : public juce::Component {
public:
    Piano();

    using Moment = HeldNotes::Moment;

    /// A finger went to another key, or to none, at this moment.
    std::function<void(int finger, std::optional<Pitch>, Moment)> onTouch;

    int firstWhiteKey() const { return first; }
    void setFirstWhiteKey(int);

    /// Letters drawn on the keys from here upwards, to show which key of the computer plays them. Empty for none.
    void showLetters(Pitch from, const juce::String& letters);

    /// Presses another key with this finger, or none. A finger holds one key at a time.
    void touch(int finger, std::optional<Pitch>, Moment when = LiveEngine::Clock::now());

    void paint(juce::Graphics&) override;

private:
    void mouseDown(const juce::MouseEvent& event) override { mouseDrag(event); }
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

    bool isPressed(Pitch) const;
    void drawKey(juce::Graphics&, Pitch) const;

    int first;
    juce::String lettersOnKeys;
    int firstLetterPitch = 0;
    std::map<int, Pitch> pressed; // By finger. The mouse is finger 0.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Piano)
};

} // namespace iconsequence
