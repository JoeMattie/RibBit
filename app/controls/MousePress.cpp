#include "MousePress.h"

namespace iconsequence {

DragAction dragActionWith(const juce::ModifierKeys& held, DragAction chosen)
{
    bool asksForCopy = held.isCtrlDown() || held.isRightButtonDown();
#if JUCE_MAC
    asksForCopy = asksForCopy || held.isAltDown();
#endif
    return asksForCopy ? DragAction::copy : chosen;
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
