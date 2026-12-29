#include "ListeningVolumeControl.h"
#include "../controls/NumberControl.h"

namespace iconsequence {

namespace {
// Not only "Volume", or people would take it for Master.
constexpr auto nameOfVolume = "Playback Volume";

// A double click mutes, and another one brings the volume back.
//
// The hand can slip during the first click and move the fader, so what counts is the setting from before it. JUCE calls
// every quick click after the first one a double click, also the third, so the clicks are paired here.
class FaderThatMutes final : public mixer::VolumeFader {
public:
    explicit FaderThatMutes(ListeningVolume& volumeToMute)
        : VolumeFader(Volume{Volume::highest}, LinearHorizontal), listeningVolume(volumeToMute)
    {
        onTakeBack = [this, moveBack = onTakeBack](double valueBefore) {
            moveBack(valueBefore);
            listeningVolume.put(beforePress);
        };
    }

    juce::String getTooltip() override
    {
        return juce::String{nameOfVolume} + ": " + getTextFromValue(getValue()) + ". " + VolumeFader::getTooltip();
    }

    void mouseDown(const juce::MouseEvent& event) override
    {
        if (isPressFromOther(event))
            return;
        beforePress = listeningVolume.setting();
        isSecondClick = event.getNumberOfClicks() > 1 && !isSecondClick;
        if (!isSecondClick)
            beforeClicks = beforePress;
        VolumeFader::mouseDown(event);
    }

    void mouseDoubleClick(const juce::MouseEvent& event) override
    {
        if (!isSecondClick || hasDragEnded() || isFromOther(event))
            return;
        const auto wanted = beforeClicks.mutedOrBack();
        setValue(wanted.heard().value(), juce::sendNotificationSync);
        listeningVolume.put(wanted); // After the slider, for which 0 is an amount like any other.
    }

private:
    ListeningVolume& listeningVolume;
    ListeningVolume::Setting beforePress = listeningVolume.setting(), beforeClicks = beforePress;
    bool isSecondClick = false;
};
} // namespace

ListeningVolumeControl::ListeningVolumeControl(ListeningVolume& volumeToSet, const HeardPlayhead& heardPlayhead)
    : listeningVolume(volumeToSet), heard(heardPlayhead), fader(std::make_unique<FaderThatMutes>(volumeToSet))
{
    setName(nameOfVolume);
    fader->setTitle(nameOfVolume);
    fader->explain("How loud you hear RibBit. Not saved in the song. Double-click to mute, and again to unmute.");
    fader->setMouseClickGrabsKeyboardFocus(false);
    fader->show(listeningVolume.now());
    fader->onValueChange = [this] { listeningVolume.set(fader->volume()); };
    addAndMakeVisible(*fader);
    meterPace.startTimerHz(mixer::meterPicturesPerSecond);
}

void ListeningVolumeControl::moveWithSound()
{
    const Levels levels{.song = listeningVolume.takeLevel()}; // So it moves as the meter of Master does.
    if (meters.update(levels, LiveEngine::Clock::now(), heard.delaySeconds()))
        fader->showLevel(meters.places().master);
}

void ListeningVolumeControl::paint(juce::Graphics& g)
{
    NumberControl::paintName(g, getName(), fader->getBounds());
}

void ListeningVolumeControl::resized()
{
    constexpr int height = 27;     // Odd, as the thickness of the bar in its middle, which is on whole pixels then.
    constexpr int besideTrack = 9; // It ends where the track of the slider below ends, and not the room for its knob.
    const auto underName = getLocalBounds().withTrimmedTop(NumberControl::captionHeight);
    fader->setBounds(underName.withHeight(height).withTrimmedRight(besideTrack));
}

} // namespace iconsequence
