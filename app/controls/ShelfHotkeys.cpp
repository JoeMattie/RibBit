#include "ShelfHotkeys.h"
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

/// Whether a click on the middle of it would get there, and not to something that lies over it. The pause after a click
/// that has closed something is only for clicks.
bool isInReach(const juce::Component& part)
{
    const juce::Component* below = &part;
    for (const auto* parent = part.getParentComponent(); parent != nullptr; parent = below->getParentComponent()) {
        for (int index = parent->getNumChildComponents(); --index > parent->getIndexOfChildComponent(below);) {
            auto* above = parent->getChildComponent(index);
            const auto middle = above->getLocalPoint(&part, part.getLocalBounds().getCentre());
            const bool goesAway = dynamic_cast<const juce::TooltipWindow*>(above) != nullptr;
            if (above->isVisible() && !goesAway && above->getLocalBounds().contains(middle) &&
                above->hitTest(middle.x, middle.y))
                return false;
        }
        below = parent;
    }
    return true;
}

/// A number, a text or a list takes every key, also those that it has no use for.
bool isTypingOrChoosing()
{
    const auto* text = dynamic_cast<const juce::TextInputTarget*>(juce::Component::getCurrentlyFocusedComponent());
    return (text != nullptr && text->isTextInputActive()) || juce::Component::getNumCurrentlyModalComponents() > 0;
}

} // namespace

ShelfHotkeys::ShelfHotkeys(const Buttons& buttonsToPress, const Toggles& togglesToAsk, LetterAt letterAtPlace)
    : buttons(buttonsToPress), toggles(togglesToAsk), letterAt(std::move(letterAtPlace))
{
    juce::Desktop::getInstance().addFocusChangeListener(this);
    juce::Desktop::getInstance().addGlobalMouseListener(this);
}

ShelfHotkeys::~ShelfHotkeys()
{
    juce::Desktop::getInstance().removeGlobalMouseListener(this);
    juce::Desktop::getInstance().removeFocusChangeListener(this);
}

std::array<ComputerKey, ShelfHotkeys::count> ShelfHotkeys::keys() const
{
    using Key = juce::KeyPress;
    std::array<ComputerKey, count> all{keyAtPlace('`', letterAt), ComputerKey{Key::F1Key, "F1"},
                                       ComputerKey{Key::F2Key, "F2"}, ComputerKey{Key::F3Key, "F3"},
                                       ComputerKey{Key::F4Key, "F4"}};
    std::ranges::transform(placesUnderFirstRow, all.begin() + inRow,
                           [this](char place) { return keyAtPlace(place, letterAt); });
    return all;
}

std::optional<int> ShelfHotkeys::buttonFor(const juce::KeyPress& press) const
{
    const auto modifiers = press.getModifiers();
    if (modifiers.isCtrlDown() || modifiers.isAltDown() || modifiers.isCommandDown())
        return std::nullopt;
    const auto all = keys();
    if (modifiers.isShiftDown()) { // Only for the first one, and a Mac then reports what stands there with Shift.
        const bool isFirst = all.front().isPressedBy(press) || keyAtPlace('~', letterAt).isPressedBy(press);
        return isFirst ? std::optional{0} : std::nullopt;
    }
    const auto key = std::ranges::find_if(all, [&press](const auto& one) { return one.isPressedBy(press); });
    return key != all.end() ? std::optional{static_cast<int>(key - all.begin())} : std::nullopt;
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
    if (isTypingOrChoosing())
        return false;
    const auto index = buttonFor(press);
    if (!index || isForOthers(*index))
        return false;
    auto& button = *buttons[static_cast<std::size_t>(*index)];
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
