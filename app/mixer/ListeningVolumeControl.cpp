#include "ListeningVolumeControl.h"
#include "../controls/NumberControl.h"

namespace iconsequence {

namespace {
// A double click mutes, and another one brings the volume back.
//
// The first press can move the slider already, so what counts is the setting from before it. JUCE calls every quick
// click after the first one a double click, also the third, so the clicks are paired here.
class SliderThatMutes final : public mixer::VolumeSlider {
public:
    explicit SliderThatMutes(ListeningVolume& volumeToMute)
        : VolumeSlider(LinearHorizontal, Volume{Volume::highest}), listeningVolume(volumeToMute)
    {
        onTakeBack = [this, moveBack = onTakeBack](double valueBefore) {
            moveBack(valueBefore);
            listeningVolume.put(beforePress);
        };
    }

    void mouseDown(const juce::MouseEvent& event) override
    {
        if (isPressFromOther(event))
            return;
        beforePress = listeningVolume.setting();
        isSecondClick = event.getNumberOfClicks() > 1 && !isSecondClick;
        if (!isSecondClick)
            beforeClicks = beforePress;
        VolumeSlider::mouseDown(event);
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

ListeningVolumeControl::ListeningVolumeControl(ListeningVolume& listeningVolume)
    : VolumeControl("Volume", "Volume", std::make_unique<SliderThatMutes>(listeningVolume))
{
    const juce::String what = "How loud you hear RibBit", note = "Not saved in the song.";
    explain(what, note);
    slider->explain(what + ", from 0 to 100%. " + note + " Double-click to mute, and again to unmute.");
    slider->setMouseClickGrabsKeyboardFocus(false);
    number.setFont(look::font::readout());

    onChange = onType = [&listeningVolume](Volume volume) { listeningVolume.set(volume); };
    onGrab = beforeMove = onLetGo = [] {};
    show(listeningVolume.now());
}

void ListeningVolumeControl::paint(juce::Graphics& g)
{
    NumberControl::paintName(g, getName(), number.getBounds());
}

void ListeningVolumeControl::resized()
{
    NumberControl::place(getLocalBounds(), number, *slider);
}

} // namespace iconsequence
