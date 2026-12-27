#pragma once

#include "VolumeSlider.h"

namespace iconsequence::mixer {

// An upright fader for a volume, so halfway up is 25%.
//
// It moves by as much as the finger or the mouse does, wherever that began. A tap alone changes nothing, so the
// volume never jumps by accident.
class VolumeFader final : public VolumeSlider {
public:
    explicit VolumeFader(Volume usual);

    // The distance between the lowest and the highest position.
    float travel() const { return static_cast<float>(getHeight()) - capHeight; }

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;

private:
    static constexpr float capHeight = 22.0f;

    float heightOf(double amount) const;

    double usual;
    float slipped = 0;     // The part of the movement that could still have been a tap.
    bool isMoving = false; // Since the last press.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VolumeFader)
};

} // namespace iconsequence::mixer
