#include "MousePress.h"

namespace iconsequence {

PressButton buttonOf(const juce::MouseEvent& press)
{
    if (press.mods.isRightButtonDown())
        return PressButton::right;
    return press.mods.isMiddleButtonDown() ? PressButton::middle : PressButton::left;
}

int countCloneKeysDown(const juce::ModifierKeys& held)
{
    int count = held.isCtrlDown() ? 1 : 0;
#if JUCE_MAC
    count += held.isAltDown() ? 1 : 0;
#endif
    return count;
}

DragAction dragActionWith(PressButton button, const juce::ModifierKeys& held, DragAction chosen)
{
    return button != PressButton::left || countCloneKeysDown(held) > 0 ? DragAction::copy : chosen;
}

std::optional<FirstDirection> firstDirectionOf(juce::Point<float> way)
{
    constexpr float shaking = 4.0f;
    const auto sideways = std::abs(way.x), upOrDown = std::abs(way.y);
    if (std::max(sideways, upOrDown) < shaking)
        return std::nullopt;
    if (sideways < upOrDown)
        return FirstDirection::upOrDown;
    return way.x < 0 ? FirstDirection::left : FirstDirection::right;
}

PressTime PressTime::of(const juce::MouseEvent& event)
{
    return {.time = event.eventTime, .clickCounter = juce::Desktop::getInstance().getMouseButtonClickCounter()};
}

bool PressTime::isSecondAfter(const PressTime& first) const
{
    return clickCounter <= first.clickCounter + 1 && isSoonAfter(first);
}

bool PressTime::isSoonAfter(const PressTime& first) const
{
    return time - first.time <= juce::RelativeTime::milliseconds(juce::MouseEvent::getDoubleClickTimeout());
}

} // namespace iconsequence
