#pragma once

#include "MixerRig.h"
#include "mixer/EqCurve.h"

#include <cstdlib>
#include <functional>

namespace iconsequence::test {

// The mixer with an EQ in FX 4.
struct EqRig : MixerRig {
    EqRig() { add("EQ", 4); }

    Eq eq() const { return std::get<Eq>(app.editor.song().effects[3]); }
    void change(const Effect& effect)
    {
        REQUIRE(app.workspace.change(setEffect(3, effect)));
        deliverChanges();
    }

    void press(const juce::String& name)
    {
        find(*panel, name).onClick();
        deliverChanges();
    }
    void open() { press("Edit FX 4"); }

    mixer::EqCurve* curve()
    {
        for (auto* child : board().getChildren())
            if (auto* found = dynamic_cast<mixer::EqCurve*>(child))
                return found;
        return nullptr;
    }
    bool isOpen() { return curve() != nullptr; }

    // The number counts from 1, as on screen.
    mixer::SliderBox& box(int band, const char* name)
    {
        return find<mixer::SliderBox>(*panel, "Band " + juce::String(band) + " " + name);
    }
};

// A mouse or a finger on the curve.
class Hand {
public:
    explicit Hand(juce::Component& curveToTouch,
                  juce::ModifierKeys buttonToUse = juce::ModifierKeys::leftButtonModifier)
        : curve(curveToTouch), button(buttonToUse)
    {
    }

    void press(juce::Point<float> place)
    {
        now = pressedAt = place;
        curve.mouseDown(event(button));
    }
    void moveBy(float x, float y)
    {
        now += {x, y};
        curve.mouseDrag(event(button));
    }
    void release() { curve.mouseUp(event(button)); }
    void doubleClick(juce::Point<float> place, const std::function<void()>& beforeItCounts = [] {})
    {
        for (int click = 0; click < 2; ++click) {
            press(place);
            release();
        }
        beforeItCounts();
        curve.mouseDoubleClick(event(button));
    }
    void hover(juce::Point<float> place)
    {
        now = place;
        curve.mouseMove(event({}));
    }
    void turnWheel(juce::Point<float> place, int notches, const std::function<void()>& beforeItCounts = [] {})
    {
        hover(place);
        beforeItCounts();
        const float up = notches < 0 ? -WheelNotches::oneNotch : WheelNotches::oneNotch;
        for (int notch = 0; notch < std::abs(notches); ++notch)
            curve.mouseWheelMove(event({}), {0.0f, up, false, false, false});
    }

private:
    juce::MouseEvent event(juce::ModifierKeys mods) const
    {
        using Source = juce::MouseInputSource;
        return {juce::Desktop::getInstance().getMainMouseSource(),
                now,
                mods,
                Source::defaultPressure,
                Source::defaultOrientation,
                Source::defaultRotation,
                Source::defaultTiltX,
                Source::defaultTiltY,
                &curve,
                &curve,
                juce::Time{},
                pressedAt,
                juce::Time{},
                1,
                now != pressedAt};
    }

    juce::Component& curve;
    const juce::ModifierKeys button;
    juce::Point<float> now, pressedAt;
};

inline constexpr float slip = 5.0f; // The first part of a movement does not count, in each direction.

} // namespace iconsequence::test
