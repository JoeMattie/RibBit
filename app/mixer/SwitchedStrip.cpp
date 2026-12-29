#include "SwitchedStrip.h"

namespace iconsequence::mixer {

SwitchedStrip::SwitchedStrip(const juce::String& label, const juce::String& name, Volume usual,
                             const juce::String& muted, const juce::String& soloed, look::ColourName litMute)
    : VolumeControl(label, name + " volume", usual),
      whatMuteDoes("Silences " + muted + "."),
      whatSoloDoes("Only " + soloed + " are heard, and of those only the ones that are not muted.")
{
    setTitle(name);
    add(mute, litMute, &look::Skin::textOnMute, name + " mute");
    add(solo, &look::Skin::soloOn, &look::Skin::textOnSolo, name + " solo");
    describeSwitches();
    mute.placeNow = [this] { return placeOfMute(); };
    solo.placeNow = [this] { return placeOfSolo(); };
    mute.keepStill = [this] { return keepMuteStill(); };
    solo.keepStill = [this] { return keepSoloStill(); };
    mute.onClick = [this] {
        if (mute.isStillMeant())
            onMute();
    };
    solo.onClick = [this] {
        if (solo.isStillMeant())
            onSolo();
    };
    mute.rightClick.action = [this] { return onRightClickMute(); };
    solo.rightClick.action = [this] { return onRightClickSolo(); };
}

void SwitchedStrip::add(juce::TextButton& button, look::ColourName whenOn, look::ColourName wordWhenOn,
                        const juce::String& name)
{
    look::setColour(button, juce::TextButton::buttonOnColourId, whenOn);
    look::setColour(button, juce::TextButton::textColourOnId, wordWhenOn);
    button.setTitle(name);
    button.setToggleable(true); // Screen readers say whether it is on.
    button.setMouseClickGrabsKeyboardFocus(false);
    look::setSmallWords(button);
    addAndMakeVisible(button);
}

void SwitchedStrip::showSwitches(bool isMuted, bool isSolo)
{
    mute.setToggleState(isMuted, juce::dontSendNotification);
    solo.setToggleState(isSolo, juce::dontSendNotification);
}

void SwitchedStrip::showSwitchesInNote(bool isMuteInNoteNow, bool isSoloInNoteNow)
{
    const bool wasOther = std::exchange(isMuteInNote, isMuteInNoteNow) != isMuteInNoteNow;
    if (std::exchange(isSoloInNote, isSoloInNoteNow) == isSoloInNoteNow && !wasOther)
        return;
    describeSwitches();
    repaint();
}

void SwitchedStrip::describeSwitches()
{
    const auto explain = [](juce::TextButton& button, const juce::String& explanation, bool isChangedByNote) {
        button.setTooltip(button.getTitle() + ". " + explanation + (isChangedByNote ? howToTakeOutOfNote : ""));
    };
    explain(mute, whatMuteDoes, isMuteInNote);
    explain(solo, whatSoloDoes, isSoloInNote);
}

void SwitchedStrip::paintOverChildren(juce::Graphics& g)
{
    VolumeControl::paintOverChildren(g);
    if (isMuteInNote)
        look::drawInNote(g, look::drawnPart(mute) + mute.getPosition());
    if (isSoloInNote)
        look::drawInNote(g, look::drawnPart(solo) + solo.getPosition());
}

// Each button takes all the space around it, because it is drawn narrower than a finger.
void SwitchedStrip::resized()
{
    placeFader(spaceForSends);
    auto area = spaceUnderNumber();
    const auto place = [](juce::TextButton& button, juce::Rectangle<int> space) {
        button.setBounds(space);
        look::setMargins(button, {space.getHeight() - look::size::touchTarget, 0, 0, besideStrip});
    };
    place(solo, area.removeFromBottom((area.getHeight() + 1) / 2));
    place(mute, area);
}

} // namespace iconsequence::mixer
