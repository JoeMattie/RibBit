#include "ListeningVolumeControl.h"
#include "../controls/NumberControl.h"

namespace iconsequence {

ListeningVolumeControl::ListeningVolumeControl(ListeningVolume& listeningVolume)
    : VolumeControl("Volume", "Volume",
                    std::make_unique<mixer::VolumeSlider>(juce::Slider::LinearHorizontal, Volume{Volume::highest}))
{
    explain("How loud you hear RibBit", "Not saved in the song.");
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
