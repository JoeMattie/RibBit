#include "TrackStrip.h"

namespace iconsequence::mixer {

void SilentSign::paint(juce::Graphics& g)
{
    look::drawSilentSign(g, getLocalBounds().toFloat(), look::colour::text);
}

std::unique_ptr<juce::AccessibilityHandler> SilentSign::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::image);
}

TrackStrip::TrackStrip(int number)
    : VolumeControl("Track " + juce::String(number), "Track " + juce::String(number) + " volume",
                    TrackSettings{}.volume)
{
    addSends();
    add(mute, &look::Skin::muteOn, &look::Skin::textOnMute, getName() + " mute");
    add(solo, &look::Skin::soloOn, &look::Skin::textOnSolo, getName() + " solo");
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
    addChildComponent(silentSign);
}

void TrackStrip::addSends()
{
    for (int place = 1; place <= effectPlaceCount; ++place) {
        const auto textOf = [](int amount) { return juce::String(amount) + "%"; };
        auto* box = sends.add(new SliderBox("", {Volume::lowest, Volume::highest, 0}, textOf));
        box->setTitle(getName() + " send to FX " + juce::String(place));
        explainSend(place - 1);
        addAndMakeVisible(box);
    }
}

void TrackStrip::explainSend(int place)
{
    const auto* kind = shownKinds[static_cast<size_t>(place)];
    const juce::String note{kind == nullptr ? "" : kind->note};
    sends[place]->setEnabled(kind != nullptr);
    sends[place]->setTooltip(sends[place]->getTitle() + ", from 0 to 100%. " + (note.isEmpty() ? note : note + ". ") +
                             "Drag to change. Double-click to return to 0%.");
}

void TrackStrip::add(juce::TextButton& button, look::ColourName whenOn, look::ColourName wordWhenOn,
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

void TrackStrip::show(const TrackSettings& settings, const juce::String& whySilent)
{
    VolumeControl::show(settings.volume);
    for (int place = 0; place < sends.size(); ++place)
        sends[place]->showAmount(settings.sends[static_cast<size_t>(place)].value());
    mute.setToggleState(settings.mute, juce::dontSendNotification);
    solo.setToggleState(settings.solo, juce::dontSendNotification);

    // Screen readers say it on the track, and again on the sign itself.
    setDescription(whySilent);
    silentSign.setTitle(whySilent);
    silentSign.setTooltip(whySilent);
    silentSign.setVisible(whySilent.isNotEmpty());
}

void TrackStrip::showEffects(const EffectPlaces& effects)
{
    for (int place = 0; place < sends.size(); ++place) {
        const auto index = static_cast<size_t>(place);
        const auto* kind = kindOf(effects[index]);
        if (std::exchange(shownKinds[index], kind) != kind)
            explainSend(place);
    }
}

void TrackStrip::showOnlySendTo(std::optional<int> place)
{
    onlyPlace = place;
    for (int index = 0; index < sends.size(); ++index) {
        sends[index]->setVisible(!onlyPlace || index == *onlyPlace);
        if (!sends[index]->isVisible())
            sends[index]->endDrag();
    }
    placeLabel(onlyPlace ? aboveOnlySend : 0);
    resized();
}

void TrackStrip::showSwitchesInNote(bool isMuteInNoteNow, bool isSoloInNoteNow)
{
    const bool wasOther = std::exchange(isMuteInNote, isMuteInNoteNow) != isMuteInNoteNow;
    if (std::exchange(isSoloInNote, isSoloInNoteNow) == isSoloInNoteNow && !wasOther)
        return;
    describeSwitches();
    repaint();
}

void TrackStrip::describeSwitches()
{
    const auto explain = [](juce::TextButton& button, const juce::String& explanation, bool isChangedByNote) {
        button.setTooltip(button.getTitle() + ". " + explanation + (isChangedByNote ? howToTakeOutOfNote : ""));
    };
    explain(mute, "Silences this track.", isMuteInNote);
    explain(solo, "Only tracks on solo are heard, and of those only the ones that are not muted.", isSoloInNote);
}

void TrackStrip::forgetInput()
{
    VolumeControl::forgetInput();
    for (auto* send : sends)
        send->endDrag();
}

void TrackStrip::paintOverChildren(juce::Graphics& g)
{
    VolumeControl::paintOverChildren(g);
    if (isMuteInNote)
        look::drawInNote(g, mute.getBounds());
    if (isSoloInNote)
        look::drawInNote(g, solo.getBounds());
}

void TrackStrip::resized()
{
    constexpr int spaceBetweenSends = 3;
    for (int place = 0; place < sends.size(); ++place) {
        const int above = place == onlyPlace ? aboveOnlySend : place * sendStep;
        sends[place]->setBounds(0, aboveSends + above, getWidth(), sendStep - spaceBetweenSends);
    }
    placeFader(spaceForSends);
    auto area = spaceUnderNumber();
    solo.setBounds(area.removeFromBottom(look::size::touchTarget));
    mute.setBounds(area.withSizeKeepingCentre(area.getWidth(), look::size::touchTarget));
    silentSign.setBounds(labelRow().withWidth(14)); // The name begins right after it.
}

} // namespace iconsequence::mixer
