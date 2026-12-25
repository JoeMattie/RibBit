#pragma once

#include "../controls/TypedNumber.h"
#include "VolumeFader.h"

namespace iconsequence::mixer {

// One strip of the mixer: a fader, and to its right a label above the amount in digits, which can also be typed. The
// space under the digits and the one above the fader stay free. TrackStrip fills them.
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

    static constexpr int width = 69; // So that all tracks and the master stand side by side.

protected:
    juce::Rectangle<int> spaceUnderNumber() const;
    juce::Rectangle<int> spaceAboveFader() const;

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
