#pragma once

#include "app.h"

#include "mixer/VolumeFader.h"

namespace iconsequence::test {

// A mouse for one fader. Each one can hold its own, as two fingers do.
class FaderMouse {
public:
    explicit FaderMouse(mixer::VolumeFader& faderToUse) : fader(faderToUse) {}

    void press(float y)
    {
        now = pressedAt = {20.0f, y};
        fader.mouseDown(event(false));
    }
    void moveTo(float y)
    {
        now.y = y;
        fader.mouseDrag(event(true));
    }
    void release() { fader.mouseUp(event(true)); }
    // The last movement comes with the release, without a drag event of its own.
    void releaseAt(float y)
    {
        now.y = y;
        release();
    }

    // In small moves, as a hand does. Up is negative.
    void drag(float distance)
    {
        constexpr int moves = 20;
        press(80.0f);
        for (int move = 1; move <= moves; ++move)
            moveTo(80.0f + distance * static_cast<float>(move) / static_cast<float>(moves));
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
    void turnWheel(float notches) { turnWheel(notches, false); }
    void turnWheelInertial(float notches) { turnWheel(notches, true); }

private:
    void turnWheel(float notches, bool isInertial)
    {
        constexpr float notch = 120.0f / 256.0f; // As on Windows.
        fader.mouseWheelMove(event(false).withNewPosition(now), {0.0f, notch * notches, false, false, isInertial});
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

    mixer::VolumeFader& fader;
    juce::Point<float> now, pressedAt;
};

} // namespace iconsequence::test
