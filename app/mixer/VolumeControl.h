#pragma once

#include "../controls/TypedNumber.h"
#include "VolumeFader.h"

namespace iconsequence::mixer {

// One strip of the mixer: a label, a fader, and the amount in digits, which can also be typed. The row at the
// bottom stays free. TrackStrip fills it.
class VolumeControl : public juce::Component {
public:
    // The label is short, for the eye. The name is for screen readers and tooltips.
    VolumeControl(const juce::String& label, const juce::String& name, Volume usual);

    void show(Volume);

    // Forgets a drag and a number that is being typed. For another song, which neither of them was meant for.
    void forgetInput();

    std::function<void(Volume)> onChange; // The fader was moved. More may follow.
    std::function<void(Volume)> onType;   // Another number was typed.
    std::function<void()> onGrab;         // A finger or the mouse took hold of the fader.
    std::function<void()> beforeMove;     // Something here is about to change the amount. Call show() first.
    std::function<void()> onLetGo;        // And let go of it.

    void paint(juce::Graphics&) override;
    void resized() override;

protected:
    // Free for what a strip wants to show beside its fader.
    juce::Rectangle<int> spaceUnderNumber() const;

private:
    void editNumber();
    void useTypedNumber();
    void showNumber();

    VolumeFader fader;
    TypedNumber number;
    bool isNumberOutdated = false; // It was typed for another amount or another song.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VolumeControl)
};

} // namespace iconsequence::mixer
