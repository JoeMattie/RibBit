#include "HoldToHearButton.h"

namespace iconsequence {

namespace {
constexpr int lostReleaseChecksPerSecond = 10;

// Asks the system for a mouse, because JUCE only hears of a lost release at the next mouse event. A pen on Windows
// holds no mouse button down.
bool isStillDown(const juce::MouseInputSource& finger)
{
    const auto isMouse = finger.getType() == juce::MouseInputSource::InputSourceType::mouse;
    return finger.isDragging() &&
           (!isMouse || juce::ModifierKeys::getCurrentModifiersRealtime().isAnyMouseButtonDown());
}
} // namespace

HoldToHearButton::HoldToHearButton(NotePreview& notePreview) : TextButton("Hold to hear"), preview(notePreview)
{
    setTitle(getButtonText()); // JUCE does not read out the text of a button that answers screen readers itself.
    setTooltip("Plays the note under the cursor for as long as you hold it, or C-2 where there is no note");
}

HoldToHearButton::~HoldToHearButton()
{
    release();
}

void HoldToHearButton::mouseDown(const juce::MouseEvent& event)
{
    TextButton::mouseDown(event);
    if (finger || !isEnabled() || !event.mods.isLeftButtonDown())
        return;
    finger = event.source;
    press();
    startTimerHz(lostReleaseChecksPerSecond);
}

void HoldToHearButton::mouseUp(const juce::MouseEvent& event)
{
    TextButton::mouseUp(event);
    if (finger == event.source)
        release();
}

bool HoldToHearButton::keyPressed(const juce::KeyPress& key)
{
    if (key != juce::KeyPress::returnKey)
        return false;
    if (!isHeldByKey && !finger) { // The key repeats while it is held.
        isHeldByKey = true;
        press();
    }
    return true;
}

bool HoldToHearButton::keyStateChanged(bool)
{
    if (isHeldByKey && !juce::KeyPress::isKeyCurrentlyDown(juce::KeyPress::returnKey))
        release();
    return false;
}

void HoldToHearButton::focusLost(FocusChangeType cause)
{
    TextButton::focusLost(cause);
    if (isHeldByKey)
        release();
}

void HoldToHearButton::visibilityChanged()
{
    TextButton::visibilityChanged();
    releaseUnlessUsable();
}

void HoldToHearButton::enablementChanged()
{
    TextButton::enablementChanged();
    releaseUnlessUsable();
}

void HoldToHearButton::parentHierarchyChanged()
{
    TextButton::parentHierarchyChanged();
    if (getParentComponent() == nullptr)
        release();
}

void HoldToHearButton::releaseUnlessUsable()
{
    if (!isVisible() || !isEnabled())
        release();
}

void HoldToHearButton::press()
{
    preview.hold();
    setToggleState(true, juce::dontSendNotification); // Looks pressed even when the finger slides off.
}

void HoldToHearButton::release()
{
    stopTimer();
    if (!finger && !isHeldByKey)
        return;
    finger.reset();
    isHeldByKey = false;
    preview.letGo();
    setToggleState(false, juce::dontSendNotification);
}

void HoldToHearButton::timerCallback()
{
    if (finger && !isStillDown(*finger))
        release();
}

// A screen reader cannot hold a button down, so it gets a short note.
std::unique_ptr<juce::AccessibilityHandler> HoldToHearButton::createAccessibilityHandler()
{
    const auto actions = juce::AccessibilityActions{}.addAction(juce::AccessibilityActionType::press,
                                                                [this] { preview.playShortNote(); });
    return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::button, actions);
}

} // namespace iconsequence
