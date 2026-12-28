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
    add(mute, &look::Skin::muteOn, &look::Skin::textOnMute, getName() + " mute", "Silences this track.");
    add(solo, &look::Skin::soloOn, &look::Skin::textOnSolo, getName() + " solo",
        "Only tracks on solo are heard, and of those only the ones that are not muted.");
    mute.onClick = [this] { onMute(); };
    solo.onClick = [this] { onSolo(); };
    addChildComponent(silentSign);
}

void TrackStrip::add(juce::TextButton& button, look::ColourName whenOn, look::ColourName wordWhenOn,
                     const juce::String& name, const juce::String& explanation)
{
    look::setColour(button, juce::TextButton::buttonOnColourId, whenOn);
    look::setColour(button, juce::TextButton::textColourOnId, wordWhenOn);
    button.setTitle(name);
    button.setTooltip(name + ". " + explanation);
    button.setToggleable(true); // Screen readers say whether it is on.
    button.setMouseClickGrabsKeyboardFocus(false);
    look::setSmallWords(button);
    addAndMakeVisible(button);
}

void TrackStrip::show(const TrackSettings& settings, const juce::String& whySilent)
{
    VolumeControl::show(settings.volume);
    mute.setToggleState(settings.mute, juce::dontSendNotification);
    solo.setToggleState(settings.solo, juce::dontSendNotification);

    // Screen readers say it on the track, and again on the sign itself.
    setDescription(whySilent);
    silentSign.setTitle(whySilent);
    silentSign.setTooltip(whySilent);
    silentSign.setVisible(whySilent.isNotEmpty());
}

void TrackStrip::showSwitchesInNote(bool isMuteInNoteNow, bool isSoloInNoteNow)
{
    const bool wasOther = std::exchange(isMuteInNote, isMuteInNoteNow) != isMuteInNoteNow;
    if (std::exchange(isSoloInNote, isSoloInNoteNow) != isSoloInNoteNow || wasOther)
        repaint();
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
    VolumeControl::resized();
    auto area = spaceUnderNumber();
    solo.setBounds(area.removeFromBottom(look::size::touchTarget));
    mute.setBounds(area.withSizeKeepingCentre(area.getWidth(), look::size::touchTarget));
    silentSign.setBounds(spaceAboveFader().withWidth(14)); // The name begins right after it.
}

} // namespace iconsequence::mixer
