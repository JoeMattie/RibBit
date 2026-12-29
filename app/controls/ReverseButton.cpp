#include "ReverseButton.h"

namespace iconsequence {

namespace {
Reverse afterTap(Reverse before)
{
    return before == Reverse::off ? Reverse::notes : Reverse::off;
}

Reverse afterHold(Reverse before)
{
    return before == Reverse::sound ? Reverse::notes : Reverse::sound;
}
} // namespace

ReverseButton::ReverseButton(Workspace& workspaceToTurn)
    : ToolButton(Icon::playBackwards, "Reverse", "Reverse",
                 "The song plays from right to left, and each note has its normal sound. Nothing in the song changes, "
                 "and exported files play forwards"),
      workspace(workspaceToTurn)
{
    onClick = [this] { tap(); };
    refresh();
}

void ReverseButton::refresh()
{
    const auto now = workspace.reverse();
    setLitColours(now == Reverse::sound ? &look::Skin::ribbitRed : &look::Skin::active, &look::Skin::textOnActive);
    setOn(now != Reverse::off);
}

ReverseButton::Press ReverseButton::pressAt(juce::Time when) const
{
    if (firstTap) {
        const auto since = (when - firstTap->began).inMilliseconds();
        if (since >= 0 && since < juce::MouseEvent::getDoubleClickTimeout())
            return {when, firstTap->before, true};
    }
    return {when, workspace.reverse(), false};
}

void ReverseButton::tap()
{
    const auto press = std::exchange(held, {}).value_or(pressAt(juce::Time::getCurrentTime()));
    firstTap = press.isSecond ? std::nullopt : std::optional{press};
    workspace.setReverse(press.isSecond ? afterHold(press.before) : afterTap(press.before));
}

void ReverseButton::mouseDown(const juce::MouseEvent& event)
{
    held = pressAt(event.eventTime);
    if (afterHold(held->before) == Reverse::sound)
        workspace.prepareSoundBackwards(true);
    ToolButton::mouseDown(event);
}

void ReverseButton::mouseUp(const juce::MouseEvent& event)
{
    ToolButton::mouseUp(event);
    held.reset();
    workspace.prepareSoundBackwards(false);
}

void ReverseButton::buttonStateChanged()
{
    if (!isDown() || !held)
        stopTimer();
    else if (!isTimerRunning())
        startTimer(millisecondsToHold);
}

void ReverseButton::timerCallback()
{
    stopTimer();
    const auto press = std::exchange(held, {});
    if (!press) // A key was quicker.
        return;
    endPress();
    firstTap.reset();
    workspace.setReverse(afterHold(press->before));
}

} // namespace iconsequence
