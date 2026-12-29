#include "ListeningVolume.h"

namespace iconsequence {

namespace {
// Not "sound.", because those keys belong to the device and go into the file together with it.
constexpr auto key = "listening.volume";
constexpr double glideSeconds = 0.02; // A jump would click.

float gainOf(Volume volume)
{
    return static_cast<float>(volume.value()) / static_cast<float>(Volume::highest);
}

// Anything but a whole number counts as 100 percent, or a damaged file would start RibBit without a sound.
Volume storedIn(const juce::PropertySet& storage)
{
    const auto text = storage.getValue(key).trim();
    const auto digits = text.startsWithChar('-') ? text.substring(1) : text;
    const bool isNumber = digits.isNotEmpty() && digits.containsOnly("0123456789");
    return Volume::clamped(isNumber ? text.getIntValue() : Volume::highest);
}
} // namespace

ListeningVolume::Setting ListeningVolume::Setting::mutedOrBack() const
{
    if (isMuted)
        return {volume};
    if (volume == Volume{Volume::lowest})
        return {Volume{Volume::highest}};
    return {volume, true};
}

ListeningVolume::ListeningVolume(juce::PropertySet& storage)
    : stored(storage), current{storedIn(storage)}, wantedGain(gainOf(now()))
{
}

void ListeningVolume::set(Volume volume)
{
    if (volume != now())
        put({volume});
}

void ListeningVolume::put(const Setting& wanted)
{
    current = wanted;
    stored.setValue(key, wanted.volume.value());
    wantedGain = gainOf(now());
}

void ListeningVolume::prepare(double sampleRate)
{
    gain.setCurrentAndTargetValue(wantedGain);
    gain.reset(sampleRate, glideSeconds);
}

void ListeningVolume::process(float* left, float* right, int frameCount) noexcept
{
    turnDown(left, right, frameCount);
    const auto length = static_cast<std::size_t>(frameCount);
    const float level = std::max(loudestSample({left, length}), loudestSample({right, length}));
    float before = loudest.load(std::memory_order_relaxed);
    while (before < level && !loudest.compare_exchange_weak(before, level, std::memory_order_relaxed)) {
    }
}

void ListeningVolume::turnDown(float* left, float* right, int frameCount) noexcept
{
    gain.setTargetValue(wantedGain);
    if (!gain.isSmoothing() && juce::exactlyEqual(gain.getTargetValue(), 1.0f))
        return;
    for (int frame = 0; frame < frameCount; ++frame) {
        const float factor = gain.getNextValue();
        left[frame] *= factor;
        right[frame] *= factor;
    }
}

} // namespace iconsequence
