#pragma once

#include "Rig.h"

#include "keyboard/KeyRange.h"
#include "keyboard/KeyboardArea.h"
#include "keyboard/Piano.h"
#include "keyboard/PianoLayout.h"

namespace iconsequence::test {

constexpr float silent = 0.0001f;

/// The area with the keys, without the rest of the page.
struct KeyboardRig : Rig {
    explicit KeyboardRig(std::unique_ptr<juce::PropertySet> settings = std::make_unique<juce::PropertySet>())
        : Rig(std::move(settings))
    {
        const auto place = layout::areaBounds().keyboard;
        area.setSize(place.getWidth(), place.getHeight());
    }

    /// Presses a key of the computer, or lets go of all of them. Returns whether it was used.
    bool type(char key)
    {
        area.windowKeys().isKeyDown = [](int) { return true; };
        return area.windowKeys().keyPressed(juce::KeyPress(key), nullptr);
    }
    void letGo()
    {
        area.windowKeys().isKeyDown = [](int) { return false; };
        area.windowKeys().keyStateChanged(false, nullptr);
    }

    Piano& piano() { return find<Piano>(area, "Piano keys"); }
    KeyRange& range() { return find<KeyRange>(area, "Range of the piano keys"); }

    KeyboardArea area{app};
};

} // namespace iconsequence::test
