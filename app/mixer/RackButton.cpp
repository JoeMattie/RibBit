#include "RackButton.h"

namespace iconsequence::mixer {

RackButton::RackButton(const juce::String& text, const juce::String& whatItDoes, bool isOneOfSeveral)
    : MeantSwitch(text), isChoice(isOneOfSeveral)
{
    explain(whatItDoes);
    setToggleable(true); // Screen readers say whether it is on.
    setMouseClickGrabsKeyboardFocus(false);
    look::setSmallWords(*this);
}

void RackButton::explain(const juce::String& whatItDoes)
{
    explanation = whatItDoes;
    describe();
}

void RackButton::describe()
{
    setTooltip(explanation + (isInNote() ? howToTakeOutOfNote : ""));
}

void RackButton::showInNote(bool isNowInNote)
{
    if (std::exchange(isChangedByNote, isNowInNote) == isNowInNote)
        return;
    describe();
    repaint();
}

void RackButton::paintOverChildren(juce::Graphics& g)
{
    if (hasPurpleEdge())
        look::drawInNote(g, getLocalBounds());
}

} // namespace iconsequence::mixer
