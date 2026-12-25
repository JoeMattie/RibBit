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
    if (isMeant || isHeldByMouse) // A key can use the button up while the mouse still holds it.
        isMeant = false;
}

bool DeliberatePress::wasMeant()
{
    return std::exchange(isMeant, std::nullopt).value_or(hasWaitedLongEnough());
}

bool DeliberatePress::hasWaitedLongEnough() const
{
    constexpr double milliseconds = 500.0;
    return juce::Time::getMillisecondCounterHiRes() - warnsSince >= milliseconds;
}

void DeliberatePress::mouseDown(const juce::MouseEvent&)
{
    isHeldByMouse = true;
    begin();
}

// The click has been there already, if there was one.
void DeliberatePress::mouseUp(const juce::MouseEvent&)
{
    isHeldByMouse = false;
    isMeant.reset();
}

// JUCE puts the button down for a key and a screen reader too, and once more when the mouse lets go.
void DeliberatePress::buttonStateChanged(juce::Button*)
{
    if (button.isDown() && !isHeldByMouse)
        begin();
}

} // namespace iconsequence
