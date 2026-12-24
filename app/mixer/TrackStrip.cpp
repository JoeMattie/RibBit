#include "TrackStrip.h"

namespace iconsequence::mixer {

TrackStrip::TrackStrip(int number)
    : VolumeControl("Track " + juce::String(number), "Track " + juce::String(number) + " volume",
                    TrackSettings{}.volume)
{
    add(mute, look::colour::muteOn, getName() + " mute", "Silences this track.");
    add(solo, look::colour::soloOn, getName() + " solo",
        "Only tracks on solo are heard, and of those only the ones that are not muted.");
    mute.onClick = [this] { onMute(); };
    solo.onClick = [this] { onSolo(); };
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

void TrackStrip::show(const TrackSettings& settings)
{
    VolumeControl::show(settings.volume);
    mute.setToggleState(settings.mute, juce::dontSendNotification);
    solo.setToggleState(settings.solo, juce::dontSendNotification);
}

void TrackStrip::resized()
{
    VolumeControl::resized();
    auto row = getLocalBounds().removeFromBottom(look::size::touchTarget);
    mute.setBounds(row.removeFromLeft((row.getWidth() - look::size::gap) / 2));
    solo.setBounds(row.withTrimmedLeft(look::size::gap));
}

} // namespace iconsequence::mixer
