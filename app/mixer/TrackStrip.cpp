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
    add(mute, look::colour::muteOn, getName() + " mute", "Silences this track.");
    add(solo, look::colour::soloOn, getName() + " solo",
        "Only tracks on solo are heard, and of those only the ones that are not muted.");
    mute.onClick = [this] { onMute(); };
    solo.onClick = [this] { onSolo(); };
    addChildComponent(silentSign);
}

void TrackStrip::add(juce::TextButton& button, juce::Colour whenOn, const juce::String& name,
                     const juce::String& explanation)
{
    button.setColour(juce::TextButton::buttonOnColourId, whenOn);
    button.setColour(juce::TextButton::textColourOnId, look::colour::textOnMuteAndSolo);
    button.setTitle(name);
    button.setTooltip(name + ". " + explanation);
    button.setToggleable(true); // Screen readers say whether it is on.
    button.setMouseClickGrabsKeyboardFocus(false);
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

void TrackStrip::resized()
{
    VolumeControl::resized();
    auto row = getLocalBounds().removeFromBottom(look::size::touchTarget);
    mute.setBounds(row.removeFromLeft((row.getWidth() - look::size::gap) / 2));
    solo.setBounds(row.withTrimmedLeft(look::size::gap));

    constexpr int signWidth = 32;
    constexpr int signHeight = 28;
    silentSign.setBounds(spaceUnderNumber().withSizeKeepingCentre(signWidth, signHeight));
}

} // namespace iconsequence::mixer
