#include "ShelfHotkeys.h"
#include "../keyboard/ComputerKeyboard.h"
#include "../options/Toggles.h"
#include "TypedNumber.h"

#include <algorithm>
#include <string_view>

namespace iconsequence {

namespace {

constexpr int inRow = 5;
constexpr std::string_view placesUnderFirstRow = "12345"
                                                 "QWERT"
                                                 "ASDFG"
                                                 "ZXCVB";
static_assert(inRow + placesUnderFirstRow.size() == ShelfHotkeys::count);

constexpr int shelfRowOf(int index)
{
    return index / inRow;
}
constexpr bool isDigit(int index)
{
    return shelfRowOf(index) == 1;
}
constexpr bool isStep(int index)
{
    return isDigit(index) && index % inRow >= 3;
}
constexpr bool isInRowsOfPiano(int index)
{
    return shelfRowOf(index) >= 3;
}

} // namespace

ShelfHotkeys::ShelfHotkeys(const Buttons& buttonsToPress, const Toggles& togglesToAsk, LetterAt letterAtPlace)
    : buttons(buttonsToPress), toggles(togglesToAsk), letterAt(std::move(letterAtPlace))
{
    for (int index = 0; index < count; ++index)
        if (auto* button = buttons[static_cast<std::size_t>(index)])
            button->keyNow = [this, index] { return shownKey(index); };
    juce::Desktop::getInstance().addFocusChangeListener(this);
    juce::Desktop::getInstance().addGlobalMouseListener(this);
}

ShelfHotkeys::~ShelfHotkeys()
{
    juce::Desktop::getInstance().removeGlobalMouseListener(this);
    juce::Desktop::getInstance().removeFocusChangeListener(this);
}

ComputerKey ShelfHotkeys::keyAt(int index) const
{
    constexpr int firstInRows = inRow;
    if (index == 0)
        return keyAtPlace('`', letterAt);
    if (index >= firstInRows)
        return keyAtPlace(placesUnderFirstRow[static_cast<std::size_t>(index - firstInRows)], letterAt);
    using Key = juce::KeyPress;
    const std::array codes{Key::F1Key, Key::F2Key, Key::F3Key, Key::F4Key};
    return {.keyCode = codes[static_cast<std::size_t>(index - 1)], .label = "F" + juce::String(index)};
}

/// The first one shows ~ if it has one, because more people know that than what it says without Shift.
juce::String ShelfHotkeys::shownKey(int index) const
{
    if (isInRowsOfPiano(index) && toggles.computerKeysPlayNotes())
        return {};
    if (isDigit(index)) // Also on a French keyboard, which needs Shift for them.
        return juce::String(index - inRow + 1);
    return index == 0 && letterAt('~') == U'~' ? juce::String("~") : keyAt(index).label;
}

std::optional<int> ShelfHotkeys::buttonFor(const juce::KeyPress& press) const
{
    const auto modifiers = press.getModifiers();
    if (modifiers.isCtrlDown() || modifiers.isAltDown() || modifiers.isCommandDown())
        return std::nullopt;
    if (modifiers.isShiftDown()) { // Only for the first one, and a Mac then reports what stands there with Shift.
        const bool isFirst = keyAt(0).isPressedBy(press) || keyAtPlace('~', letterAt).isPressedBy(press);
        return isFirst ? std::optional{0} : std::nullopt;
    }
    for (int index = 0; index < count; ++index)
        if (buttons[static_cast<std::size_t>(index)] && keyAt(index).isPressedBy(press))
            return index;
    return std::nullopt;
}

bool ShelfHotkeys::isForOthers(int index) const
{
    return (isInRowsOfPiano(index) && toggles.computerKeysPlayNotes()) || (isDigit(index) && isNumberChosen());
}

/// In the Synth panel, a digit begins to type the value of the control that has the keyboard. Here it would clear notes
/// instead, so it does nothing while somebody has gone to a value with the keyboard.
bool ShelfHotkeys::isNumberChosen() const
{
    const auto* chosen = juce::Component::getCurrentlyFocusedComponent();
    const bool hasNumber =
        dynamic_cast<const juce::Slider*>(chosen) != nullptr || dynamic_cast<const TypedNumber*>(chosen) != nullptr;
    return hasNumber && (chosenWithMouse.getComponent() != chosen || chosen->isMouseButtonDown(true));
}

bool ShelfHotkeys::press(const juce::KeyPress& press)
{
    if (isTypingOrChoosing() || isFromNumberPad(press.getKeyCode()))
        return false;
    const auto index = buttonFor(press);
    if (!index || isForOthers(*index))
        return false;
    auto& button = *buttons[static_cast<std::size_t>(*index)];
    constexpr auto stop = inRow + static_cast<int>(placesUnderFirstRow.find('T'));
    if (*index == stop && !button.isVisible() && newAutomation) {
        if (newAutomation->isVisible() && newAutomation->isEnabled() && isInReach(*newAutomation))
            newAutomation->onClick();
        return true;
    }
    // The pattern commands share these slots. A digit must never press the hidden note command underneath.
    if (isDigit(*index) && !button.isVisible())
        return true;
    if (button.isEnabled() && isInReach(button)) {
        held.insert_or_assign(press.getKeyCode(), *index);
        hold(button);
    }
    return true; // Or a Mac would beep.
}

void ShelfHotkeys::repeat(int keyCode)
{
    const auto key = held.find(keyCode);
    if (key == held.end() || !isStep(key->second))
        return;
    auto& button = *buttons[static_cast<std::size_t>(key->second)];
    if (button.isEnabled() && isInReach(button))
        hold(button);
}

void ShelfHotkeys::letGo(int keyCode)
{
    if (const auto key = held.extract(keyCode)) {
        auto& button = *buttons[static_cast<std::size_t>(key.mapped())];
        button.setState(button.isMouseOver() ? juce::Button::buttonOver : juce::Button::buttonNormal);
    }
}

/// As a finger does: the button looks pressed, and a step sounds until it goes up.
void ShelfHotkeys::hold(ToolButton& button)
{
    button.setState(juce::Button::buttonNormal); // A repeat is a new press.
    button.setState(juce::Button::buttonDown);
    button.onClick();
}

void ShelfHotkeys::globalFocusChanged(juce::Component* focused)
{
    if (focused != chosenWithMouse.getComponent())
        chosenWithMouse = nullptr;
}

void ShelfHotkeys::mouseDown(const juce::MouseEvent& event)
{
    auto* focused = juce::Component::getCurrentlyFocusedComponent();
    if (focused != nullptr && (focused == event.eventComponent || focused->isParentOf(event.eventComponent)))
        chosenWithMouse = focused;
}

} // namespace iconsequence
