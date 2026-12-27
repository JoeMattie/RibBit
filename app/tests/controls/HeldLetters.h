#pragma once

#include "../HiddenWindow.h"
#include "KeyboardRig.h"

#include <set>

namespace iconsequence::test {

/// Two keyboards on which some keys have other letters, such as Y and Z.
struct ChosenKeyboard {
    char32_t operator()(char place) const
    {
        switch (isGerman ? place : 0) {
        case 'Z':
            return U'y';
        case ';':
            return U'\u00f6';
        case '/':
            return U'-';
        default:
            return letterOnUsKeyboard(place);
        }
    }
    bool isGerman = true;
};

/// The keys in a window, and a system that says which letters are held. After a change of the keyboard, it goes on
/// saying so for a letter that went up under another name.
struct HeldLetters : ChosenKeyboard, KeyboardRig {
    explicit HeldLetters(bool hasTwoRows = true)
        : KeyboardRig(std::make_unique<juce::PropertySet>(), std::ref(static_cast<ChosenKeyboard&>(*this)))
    {
        app.toggles.set(Toggle::twoRowKeyboard, hasTwoRows);
        app.toggles.setComputerKeysPlayNotes(true);
        app.workspace.setWriting(false);
        area.windowKeys().isKeyDown = [this](int letter) { return heldForSystem.contains(letter); };
        area.windowKeys().isRepeat = [this] { return isRepeating; };
    }

    void press(int letter)
    {
        heldForSystem.insert(letter);
        repeat(letter, 1);
    }
    /// What a key does while it is held.
    void repeat(int letter, int times = 3)
    {
        for (int time = 0; time < times; ++time) {
            area.windowKeys().keyStateChanged(true, nullptr);
            area.windowKeys().keyPressed(juce::KeyPress(letter), nullptr);
        }
    }
    void letGoOf(int letter)
    {
        heldForSystem.erase(letter);
        area.windowKeys().keyStateChanged(false, nullptr);
    }

    bool sounds()
    {
        runSteps(1);
        return run(1000) > silent;
    }

    std::set<int> heldForSystem;
    bool isRepeating = false; ///< What the system says about every key press from now on.
    HiddenWindow window{area};
};

} // namespace iconsequence::test
