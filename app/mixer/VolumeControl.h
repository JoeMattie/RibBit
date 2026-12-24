#pragma once

#include "VolumeFader.h"

namespace iconsequence::mixer {

// One strip of the mixer: a label, a fader, and the amount in digits, which can also be typed. The row at the
// bottom stays free. TrackStrip fills it.
class VolumeControl : public juce::Component {
public:
    // The label is short, for the eye. The name is for screen readers and tooltips.
    VolumeControl(const juce::String& label, const juce::String& name, Volume usual);

    void show(Volume);

    std::function<void(Volume)> onChange; // The fader was moved. More may follow.
    std::function<void(Volume)> onType;   // Another number was typed.
    std::function<void()> onGrab;         // A finger or the mouse took hold of the fader.
    std::function<void()> beforeMove;     // It is about to move it. Call show() if the amount changed elsewhere.
    std::function<void()> onLetGo;        // And let go of it.

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void editNumber();
    void useTypedNumber();
    void showNumber();

    VolumeFader fader;
    juce::Label number;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VolumeControl)
};

} // namespace iconsequence::mixer
