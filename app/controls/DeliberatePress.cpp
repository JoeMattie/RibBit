#include "DeliberatePress.h"

namespace iconsequence {

DeliberatePress::DeliberatePress(juce::Button& watched) : button(watched)
{
    button.addMouseListener(this, false);
    button.addListener(this);
    warningAppears();
}

DeliberatePress::~DeliberatePress()
{
    button.removeListener(this);
    button.removeMouseListener(this);
}

void DeliberatePress::warningAppears()
{
    warnsSince = juce::Time::getMillisecondCounterHiRes();
    if (isMeant)
        isMeant = false;
}

bool DeliberatePress::wasMeant()
{
    const auto wasIt = isMeant.value_or(hasWaitedLongEnough());
    if (!isHeldByMouse)
        isMeant.reset();
    return wasIt;
}

bool DeliberatePress::hasWaitedLongEnough() const
{
    constexpr double milliseconds = 500.0;
    return juce::Time::getMillisecondCounterHiRes() - warnsSince >= milliseconds;
}

void DeliberatePress::begin()
{
    if (!isHeldByMouse)
        isMeant = hasWaitedLongEnough();
}

void DeliberatePress::mouseDown(const juce::MouseEvent&)
{
    begin();
    isHeldByMouse = true;
}

// The click has been there already, if there was one. Another finger can still hold the button.
void DeliberatePress::mouseUp(const juce::MouseEvent&)
{
    isHeldByMouse = button.isMouseButtonDown();
    if (!isHeldByMouse)
        isMeant.reset();
}

// JUCE puts the button down for a key and a screen reader too, and once more when the mouse lets go.
void DeliberatePress::buttonStateChanged(juce::Button*)
{
    if (button.isDown())
        begin();
}

} // namespace iconsequence
