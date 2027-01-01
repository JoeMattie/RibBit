#include "ListeningVolumeControl.h"
#include "../controls/MousePress.h"
#include "../controls/NumberControl.h"

namespace iconsequence {

namespace {
// Not only "Volume", or people would take it for Master.
constexpr auto nameOfVolume = "Playback Volume";

// A double click mutes, and another one brings the volume back.
//
// The hand can slip during the first click and move the fader, so what counts is the setting from before it. The clicks
// are paired here, because for JUCE a third quick click is a double click too, and so is one after a click beside the
// fader.
class FaderThatMutes final : public mixer::VolumeFader {
public:
    explicit FaderThatMutes(ListeningVolume& volumeToMute)
        : VolumeFader(Volume{Volume::highest}, LinearHorizontal), listeningVolume(volumeToMute)
    {
        setRange(Volume::lowest, Volume::highest, 1);
        onTakeBack = [this, moveBack = onTakeBack](double valueBefore) {
            moveBack(valueBefore);
            listeningVolume.put(beforePress);
        };
        setDoubleClickReturnValue(false, Volume::highest); // Or Option-click, or Alt-click on Windows, would go there.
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
        const auto press = PressTime::of(event);
        const bool isAfterFirst = lastPress && !isSecondClick && press.isSecondAfter(*lastPress);
        isSecondClick = isAfterFirst && event.getNumberOfClicks() > 1;
        lastPress = press;
        const bool hasOtherVolume = beforePress != afterClick; // By the wheel or a key since the first click.
        if (!isSecondClick || hasOtherVolume)
            beforeClicks = beforePress;
        VolumeFader::mouseDown(event);
    }

    void mouseUp(const juce::MouseEvent& event) override
    {
        VolumeFader::mouseUp(event);
        if (!isFromOther(event))
            afterClick = listeningVolume.setting();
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
    ListeningVolume::Setting afterClick = beforePress;
    std::optional<PressTime> lastPress;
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
    const auto caption = getLocalBounds().removeFromTop(NumberControl::captionHeight);
    g.setColour(look::colour::textQuiet);
    g.setFont(look::font::label());
    g.drawFittedText(getName(), caption.withTrimmedRight(36), juce::Justification::centredLeft, 1);
}

void ListeningVolumeControl::resized()
{
    constexpr int height = 27;     // Odd, as the thickness of the bar in its middle, which is on whole pixels then.
    const auto underName = getLocalBounds().withTrimmedTop(NumberControl::captionHeight);
    fader->setBounds(underName.withHeight(height));
}

} // namespace iconsequence
