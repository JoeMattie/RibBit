#include "RackButton.h"

namespace iconsequence::mixer {

RackButton::RackButton(const juce::String& text, const juce::String& whatItDoes, bool isOneOfSeveral)
    : MeantSwitch(text), explanation(whatItDoes), isChoice(isOneOfSeveral)
{
    setTooltip(explanation);
    setToggleable(true); // Screen readers say whether it is on.
    setMouseClickGrabsKeyboardFocus(false);
    look::setSmallWords(*this);
}

void RackButton::showInNote(bool isNowInNote)
{
    if (std::exchange(isChangedByNote, isNowInNote) == isNowInNote)
        return;
    setTooltip(explanation + (isInNote() ? howToTakeOutOfNote : ""));
    repaint();
}

void RackButton::paintOverChildren(juce::Graphics& g)
{
    if (hasPurpleEdge())
        look::drawInNote(g, getLocalBounds());
}

} // namespace iconsequence::mixer
