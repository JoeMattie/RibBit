#pragma once

#include "LevelBlocks.h"
#include "RaisedDeck.h"
#include "VolumeSlider.h"

#include <optional>

namespace iconsequence::mixer {

// A white line across a level meter. Mixer faders have 25% in the middle, Playback Volume has 50%.
// The meter keeps the same scale in both cases.
//
// It moves by as much as the finger or the mouse does, wherever that began. A tap alone changes nothing, so the
// volume never jumps by accident.
class VolumeFader : public VolumeSlider {
public:
    enum class Appearance { flat, raisedDeck };

    explicit VolumeFader(Volume usual, SliderStyle = LinearVertical, Appearance = Appearance::flat);

    void setAppearance(Appearance);
    Appearance appearance() const { return lookStyle; }
    bool isRaised() const { return lookStyle == Appearance::raisedDeck && !isHorizontal(); }

    // Exact outer fader frame bounds in local coordinates (when in raisedDeck mode).
    void setRaisedFrame(juce::Rectangle<float>);
    juce::Rectangle<float> frameBounds() const;

    // The distance between the lowest and the highest position.
    float travel() const { return upright().getHeight() - spaceForLine; }

    void showLevel(float) override;
    float level() const { return shownLevel; }

    // Called when a raised fader's lit bar count changes, with the changed vertical range in local coordinates,
    // so the board can update the outer rim glow spill.
    std::function<void(juce::Rectangle<int>)> onRimGlowChanged;

    juce::String getTooltip() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDrag(const juce::MouseEvent&) override;

private:
    static constexpr float lineThickness = 3.0f;
    static constexpr float spaceForLine = lineThickness + 2 * look::size::focusRing;

    // All of it is drawn upright. For a fader that lies on its side, the drawing is turned as a whole.
    juce::Rectangle<float> upright() const;
    juce::AffineTransform turn() const;
    grid::Pixels pixelsUnder(const juce::Graphics&) const;

    juce::Rectangle<float> bar() const;
    void drawMarks(juce::Graphics&) const;
    void drawLine(juce::Graphics&) const;

    Appearance lookStyle = Appearance::flat;
    juce::Rectangle<float> raisedFrame;
    float shownLevel = 0;
    std::optional<LevelBlocks> blocks; // As they were drawn last (flat mode).

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VolumeFader)
};

} // namespace iconsequence::mixer
