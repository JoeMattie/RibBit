#pragma once

#include "../keyboard/ComputerKeys.h"
#include "ToolButton.h"

#include <array>
#include <map>

namespace iconsequence {

class Toggles;

/// The keys of the computer that press the buttons of the left shelf. They lie like the buttons, five rows of five, and
/// go by the place of a key, so that this is so on every keyboard.
///
/// A key does what a click on its button would do right now: nothing when the button is grey or something lies over it.
/// It counts once until it goes up, and only the two Step buttons repeat. While the letters play the piano, its two
/// rows belong to the piano.
class ShelfHotkeys final : private juce::FocusChangeListener, private juce::MouseListener {
public:
    static constexpr int count = 25;
    using Buttons = std::array<ToolButton*, count>;
    using LetterAt = std::function<char32_t(char place)>;

    /// The buttons row by row from the left. Each of them learns its key. `letterAt` says what stands on the computer's
    /// keyboard.
    ShelfHotkeys(const Buttons&, const Toggles&, LetterAt);
    ~ShelfHotkeys() override;

    ToolButton* newAutomation = nullptr; // On the page, New shares T with Stop note.

    /// Returns whether the key belongs to a button, also when it did nothing.
    bool press(const juce::KeyPress&);
    void repeat(int keyCode);
    void letGo(int keyCode);

private:
    /// What the keyboard in use has at the place of this button.
    ComputerKey keyAt(int index) const;
    juce::String shownKey(int index) const;
    std::optional<int> buttonFor(const juce::KeyPress&) const;
    bool isForOthers(int index) const;
    bool isNumberChosen() const;
    static void hold(ToolButton&);

    void globalFocusChanged(juce::Component*) override;
    void mouseDown(const juce::MouseEvent&) override;

    const Buttons buttons;
    const Toggles& toggles;
    const LetterAt letterAt;
    std::map<int, int> held; ///< Which button each key holds down, by key code.
    /// Has the keyboard, but only because somebody has dragged or clicked it.
    juce::Component::SafePointer<juce::Component> chosenWithMouse;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ShelfHotkeys)
};

} // namespace iconsequence
