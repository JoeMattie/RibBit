#pragma once

#include "Rig.h"

#include "keyboard/KeyRange.h"
#include "keyboard/KeyboardArea.h"
#include "keyboard/Piano.h"
#include "keyboard/PianoLayout.h"

namespace iconsequence::test {

constexpr float silent = 0.0001f;

/// So that the tests do not depend on the keyboard of the computer that they run on.
inline char32_t letterOnUsKeyboard(char place)
{
    return static_cast<char32_t>(juce::CharacterFunctions::toLowerCase(static_cast<juce::juce_wchar>(place)));
}

/// Whether two pictures of the same size are the same in this part, which has to be inside them.
inline bool isSame(const juce::Image& one, const juce::Image& other, juce::Rectangle<float> part)
{
    REQUIRE(one.getBounds() == other.getBounds());
    const auto pixels = part.getSmallestIntegerContainer().getIntersection(one.getBounds());
    REQUIRE_FALSE(pixels.isEmpty());
    for (int y = pixels.getY(); y < pixels.getBottom(); ++y)
        for (int x = pixels.getX(); x < pixels.getRight(); ++x)
            if (one.getPixelAt(x, y) != other.getPixelAt(x, y))
                return false;
    return true;
}

/// The area with the keys, without the rest of the page.
struct KeyboardRig : Rig {
    explicit KeyboardRig(std::unique_ptr<juce::PropertySet> settings = std::make_unique<juce::PropertySet>(),
                         std::function<char32_t(char place)> letterAt = letterOnUsKeyboard)
        : Rig(std::move(settings)), area(app, std::move(letterAt))
    {
        const auto place = layout::areaBounds().keyboard;
        area.setSize(place.getWidth(), place.getHeight());
    }

    /// Presses a key of the computer, or lets go of all of them. Returns whether it was used.
    bool type(int key)
    {
        area.windowKeys().isKeyDown = [](int) { return true; };
        return area.windowKeys().keyPressed(juce::KeyPress(key), nullptr);
    }
    void letGo()
    {
        area.windowKeys().isKeyDown = [](int) { return false; };
        area.windowKeys().keyStateChanged(false, nullptr);
    }

    /// Waits for something that a timer does. Returns whether it came. A busy computer can be late with it.
    static bool waitUntil(const std::function<bool()>& isSo)
    {
        constexpr int longestWait = 100; // Of waitForTimers.
        for (int waited = 0; waited < longestWait && !isSo(); ++waited)
            waitForTimers();
        return isSo();
    }

    juce::Image pictureOfKeys()
    {
        auto& keys = find<Piano>(area, app.toggles.isOn(Toggle::twoRowKeyboard) ? "Two rows of keys" : "Piano keys");
        return keys.createComponentSnapshot(keys.getLocalBounds());
    }

    Piano& piano() { return find<Piano>(area, "Piano keys"); }
    KeyRange& range() { return find<KeyRange>(area, "Range of the piano keys"); }

    KeyboardArea area;
};

} // namespace iconsequence::test
