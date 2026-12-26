#include "DeliberatePress.h"

namespace iconsequence {

namespace {
constexpr int shortestWait = 500;

double millisecondsNow()
{
    return juce::Time::getMillisecondCounterHiRes();
}
} // namespace

DeliberatePress::DeliberatePress(juce::Button& watched) : button(watched)
{
    button.setMouseClickGrabsKeyboardFocus(false);
    button.addMouseListener(this, false);
    button.addListener(this);
    juce::Desktop::getInstance().addFocusChangeListener(this);
    all.push_back(this);
    warningAppears();
}

DeliberatePress::~DeliberatePress()
{
    std::erase(all, this);
    juce::Desktop::getInstance().removeFocusChangeListener(this);
    button.removeListener(this);
    button.removeMouseListener(this);
}

void DeliberatePress::warningAppears()
{
    const auto isAfterPress = isMeant || (pressedAt && millisecondsNow() - *pressedAt < waitAfterPress());
    waitFor(isAfterPress ? waitAfterPress() : shortestWait);
    if (isMeant)
        isMeant = false;
    partForOldFocus = nullptr;
}

void DeliberatePress::moveOldFocusTo(juce::Component& part)
{
    if (!hasFocusOrMayGetItBack())
        return;
    partForOldFocus = &part;
    moveOldFocus();
}

bool DeliberatePress::hasFocusOrMayGetItBack() const
{
    const auto* focused = juce::Component::getCurrentlyFocusedComponent();
    const auto* window = button.getPeer();
    if (focused == nullptr && window != nullptr && window->isMinimised())
        return true; // JUCE does not say then what gets it back. That shows as soon as the window is there again.
    if (focused == nullptr && window != nullptr)
        focused = window->getLastFocusedSubcomponent();
    return focused == &button;
}

// Not while the window is behind. JUCE would then give the focus to the button instead, and not tell when it is back.
void DeliberatePress::moveOldFocus()
{
    const auto* window = button.getPeer();
    if (partForOldFocus == nullptr || window == nullptr || !window->isFocused())
        return;
    if (button.hasKeyboardFocus(false))
        partForOldFocus->grabKeyboardFocus();
    if (juce::Component::getCurrentlyFocusedComponent() != nullptr)
        partForOldFocus = nullptr;
}

void DeliberatePress::pressWasLost()
{
    pressedAt = millisecondsNow();
    waitFor(waitAfterPress());
}

void DeliberatePress::windowCameBack()
{
    for (auto* press : all) {
        press->pressWasLost();
        press->moveOldFocus();
    }
}

bool DeliberatePress::wasMeant()
{
    if (!isMeant)
        begin(); // Nobody saw it.
    const auto wasIt = isMeant.value_or(false);
    if (!isHeldByMouse)
        isMeant.reset();
    return wasIt;
}

void DeliberatePress::begin()
{
    if (isHeldByMouse)
        return;
    pressedAt = millisecondsNow();
    isMeant = *pressedAt >= countsFrom;
    if (*isMeant)
        return;
    waitFor(waitAfterPress());
    if (onEarlyPress)
        onEarlyPress();
}

void DeliberatePress::waitFor(int milliseconds)
{
    countsFrom = millisecondsNow() + milliseconds;
}

int DeliberatePress::waitAfterPress()
{
    constexpr int longest = 1000; // The system's own time can be several seconds.
    return juce::jlimit(shortestWait, longest, juce::MouseEvent::getDoubleClickTimeout());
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
