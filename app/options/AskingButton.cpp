#include "AskingButton.h"

namespace iconsequence {

namespace {
constexpr int secondsToAgree = 4;
}

AskingButton::AskingButton(const juce::String& label, const juce::String& explanation, const juce::String& itsQuestion,
                           const juce::String& whatThatMeans)
    : usualLabel(label), usualExplanation(explanation), question(itsQuestion), explanationOfQuestion(whatThatMeans)
{
    onClick = [this] {
        const auto wasMeant = press.wasMeant();
        if (!isAsking && mustAsk())
            return show(true);
        if (isAsking && !wasMeant)
            return;
        show(false);
        onAgreed();
    };
    show(false);
}

void AskingButton::show(bool isQuestion)
{
    if (std::exchange(isAsking, isQuestion) != isQuestion)
        press.warningAppears();
    setButtonText(isAsking ? question : usualLabel);
    setTooltip(isAsking ? explanationOfQuestion : usualExplanation);
    look::setWarning(*this, isAsking);
    setMouseClickGrabsKeyboardFocus(!isAsking);
    if (isAsking) {
        if (partForFocus != nullptr)
            press.moveOldFocusTo(*partForFocus);
        startTimer(1000 * secondsToAgree);
    } else {
        stopTimer();
    }
}

} // namespace iconsequence
