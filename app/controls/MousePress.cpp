#include "MousePress.h"

namespace iconsequence {

PressButton buttonOf(const juce::MouseEvent& press)
{
    if (press.mods.isRightButtonDown())
        return PressButton::right;
    return press.mods.isMiddleButtonDown() ? PressButton::middle : PressButton::left;
}

DragAction dragActionWith(PressButton button, const juce::ModifierKeys& held, DragAction chosen)
{
    bool asksForCopy = button != PressButton::left || held.isCtrlDown();
#if JUCE_MAC
    asksForCopy = asksForCopy || held.isAltDown();
#endif
    return asksForCopy ? DragAction::copy : chosen;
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
