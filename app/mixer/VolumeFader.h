#pragma once

#include "LevelBlocks.h"
#include "VolumeSlider.h"

#include <optional>

namespace iconsequence::mixer {

// An upright fader for a volume, so halfway up is 25%. It is a white line across a level meter, which shows how loud it
// is at the moment, on the scale of the fader.
//
// It moves by as much as the finger or the mouse does, wherever that began. A tap alone changes nothing, so the
// volume never jumps by accident.
class VolumeFader final : public VolumeSlider {
public:
    explicit VolumeFader(Volume usual);

    // The distance between the lowest and the highest position.
    float travel() const { return static_cast<float>(getHeight()) - spaceForLine; }

    void showLevel(float) override;
    float level() const { return shownLevel; }
    void showInNote(bool) override;

    juce::String getTooltip() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;

private:
    static constexpr float lineThickness = 3.0f;
    static constexpr float spaceForLine = lineThickness + 2 * look::size::focusRing;

    juce::Rectangle<float> bar() const;
    void drawMarks(juce::Graphics&) const;
    void drawLine(juce::Graphics&) const;

    float shownLevel = 0;
    std::optional<LevelBlocks> blocks; // As they were drawn last.
    bool isInNote = false;
    float slipped = 0;     // The part of the movement that could still have been a tap.
    bool isMoving = false; // Since the last press.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VolumeFader)
};

} // namespace iconsequence::mixer
