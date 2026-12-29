#pragma once

#include "EffectSettings.h"
#include "SliderBox.h"
#include "SquashHistory.h"

namespace iconsequence::mixer {

// How far below the top of the picture of a compressor a loudness lies, in a picture of this height.
struct LoudnessScale {
    static constexpr float loudest = 6, quietest = SquashHistory::quietest; // At the top and at the bottom.

    static float below(float decibels, float height) { return height * (loudest - decibels) / (loudest - quietest); }
};

// The threshold of a compressor, as a line across the picture of the sound. A hand can take it near the line or at its
// name, and it goes up and down with the hand. After that, the arrow keys move it. Screen readers have the slider in the
// rack.
class ThresholdLine final : public SliderBox {
public:
    explicit ThresholdLine(const EffectSetting&);

    float lineAt() const; // From the top.
    juce::Rectangle<int> labelArea() const;

    bool hitTest(int x, int y) override;
    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ThresholdLine)
};

} // namespace iconsequence::mixer
