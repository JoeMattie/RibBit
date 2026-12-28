#include "VolumeSlider.h"

#include <cmath>

namespace iconsequence::mixer {

namespace {
constexpr int percentPerNotch = 1;
} // namespace

VolumeSlider::VolumeSlider(SliderStyle style, Volume usual) : MixerSlider(style, percentPerNotch)
{
    auto range = squareLaw();
    range.interval = 1; // For the arrow keys and for screen readers.
    setNormalisableRange(range);
    setDoubleClickReturnValue(true, usual.value());
    textFromValueFunction = [](double amount) { return juce::String(juce::roundToInt(amount)) + "%"; };
    show(usual);
}

double VolumeSlider::positionOf(double amount)
{
    return std::sqrt(amount / Volume::highest);
}

juce::NormalisableRange<double> VolumeSlider::squareLaw()
{
    return {
        static_cast<double>(Volume::lowest), static_cast<double>(Volume::highest),
        [](double, double highest, double position) { return highest * position * position; },
        [](double, double, double amount) { return positionOf(amount); },
        [](double lowest, double highest, double amount) { return juce::jlimit(lowest, highest, std::round(amount)); }};
}

} // namespace iconsequence::mixer
