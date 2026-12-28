#pragma once

#include "EscapableSlider.h"

namespace iconsequence {

// Where the three sliders for a colour stand, each from 0 to 1. The colour alone does not say it: grey has no hue, and
// black has no saturation either.
struct ColourMix {
    float hue = 0, saturation = 0, brightness = 0;

    // Keeps from `before` what this colour does not say.
    static ColourMix of(juce::Colour, const ColourMix& before);
    juce::Colour colour() const { return juce::Colour::fromHSV(hue, saturation, brightness, 1.0f); }
};

// A box each for the hue, saturation and brightness of a colour. Each has a bar that shows which colour every place on
// it gives. Whoever has them keeps the colour, and shows it here with show().
class ColourSliders final : public juce::Component {
public:
    ColourSliders();
    ~ColourSliders() override;

    static constexpr int sliderWidth = 196, sliderHeight = 48;
    static constexpr int widthOfAll = 3 * sliderWidth + 2 * look::size::gap;

    void show(const ColourMix&);
    // The hand that still holds one changes nothing more until its next press.
    void endDrag();

    // Set all of these.
    std::function<void()> onGrab, onLetGo;
    // `isHeld` is false for the wheel and the keys. They never let go.
    std::function<void(const ColourMix& wanted, bool isHeld)> onMove;
    std::function<void()> onTakeBack; // Escape during a drag

    void resized() override;

private:
    class Slider;

    void add(Slider&, float ColourMix::* part);

    ColourMix mix;
    std::unique_ptr<Slider> hue, saturation, brightness;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ColourSliders)
};

} // namespace iconsequence
