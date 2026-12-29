#pragma once

#include "app.h"

#include <cstdlib>

namespace iconsequence::test {

// A mouse for one fader or box of the mixer. Each one can hold its own, as two fingers do.
class FaderMouse {
public:
    explicit FaderMouse(juce::Slider& faderToUse) : fader(faderToUse) {}

    void press(float y) { pressAt({20.0f, y}); }
    void pressAt(juce::Point<float> place)
    {
        now = pressedAt = place;
        fader.mouseDown(event(false));
    }
    void moveTo(float y) { moveTo(juce::Point{now.x, y}); }
    void moveTo(juce::Point<float> place)
    {
        now = place;
        fader.mouseDrag(event(true));
    }
    void release() { fader.mouseUp(event(true)); }
    // The last movement comes with the release, without a drag event of its own.
    void releaseAt(float y) { releaseAt(juce::Point{now.x, y}); }
    void releaseAt(juce::Point<float> place)
    {
        now = place;
        release();
    }

    // In small moves, as a hand does. Up is negative.
    void drag(float distance) { dragBy({0.0f, distance}); }
    void dragBy(juce::Point<float> way)
    {
        constexpr int moves = 20;
        press(80.0f);
        for (int move = 1; move <= moves; ++move)
            moveTo(pressedAt + way * (static_cast<float>(move) / static_cast<float>(moves)));
        release();
    }
    void doubleClick()
    {
        for (int click = 0; click < 2; ++click) {
            press(80.0f);
            release();
        }
        fader.mouseDoubleClick(event(false));
    }
    static constexpr float oneNotch = 60.0f / 256.0f;             // As JUCE reports it on Windows.
    static constexpr float enoughOfTrackpad = 48 * 0.5f / 256.0f; // 48 points, for the same step.

    void turnWheel(int notches) // An ordinary mouse sends one event for each.
    {
        for (int notch = 0; notch < std::abs(notches); ++notch)
            sendWheel(notches < 0 ? -oneNotch : oneNotch, false, false);
    }
    void swipe(float steps) { sendWheel(enoughOfTrackpad * steps, true, false); } // One event of a trackpad.
    void swipeInertial(float steps) { sendWheel(enoughOfTrackpad * steps, true, true); }

private:
    void sendWheel(float up, bool isSmooth, bool isInertial)
    {
        fader.mouseWheelMove(event(false).withNewPosition(now), {0.0f, up, false, isSmooth, isInertial});
    }

    juce::MouseEvent event(bool isDrag) const
    {
        using Source = juce::MouseInputSource;
        const auto mods = juce::ModifierKeys{};
        return {juce::Desktop::getInstance().getMainMouseSource(),
                now,
                mods,
                Source::defaultPressure,
                Source::defaultOrientation,
                Source::defaultRotation,
                Source::defaultTiltX,
                Source::defaultTiltY,
                &fader,
                &fader,
                juce::Time{},
                pressedAt,
                juce::Time{},
                1,
                isDrag};
    }

    juce::Slider& fader;
    juce::Point<float> now, pressedAt;
};

} // namespace iconsequence::test
