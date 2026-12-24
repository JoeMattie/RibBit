#include "synth/mix/Mixer.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

namespace {

constexpr double gainSeconds = 0.02;

/// Makes eight square waves at full velocity, with the faders where they start, just fit below full scale.
constexpr float headroom = 0.3125f;

float gainOf(Volume volume)
{
    return headroom * static_cast<float>(volume.value()) / static_cast<float>(Volume::highest);
}

float loudestIn(std::span<const float> samples)
{
    float loudest = 0;
    for (const float sample : samples)
        loudest = std::max(loudest, std::abs(sample));
    return loudest;
}

} // namespace

Mixer::Mixer(double sampleRate) : gainFrames(static_cast<int>(gainSeconds * sampleRate)), limiter(sampleRate) {}

std::array<float, trackCount> Mixer::faders() const
{
    std::array<float, trackCount> now{};
    std::ranges::transform(gains, now.begin(), &SmoothGain::now);
    return now;
}

Levels Mixer::mix(const std::array<TrackSettings, trackCount>& settings,
    const TrackBlocks& tracks,
    const TrackBlocks& earlier,
    StereoBlock out)
{
    out.clear();
    Levels levels;
    for (std::size_t track = 0; track < tracks.size(); ++track) {
        SmoothGain& gain = gains[track];
        const float wanted = gainOf(settings[track].volume);
        if (isFirstMix)
            gain.jumpTo(wanted);
        else
            gain.moveTo(wanted, gainFrames);
        for (std::size_t frame = 0; frame < out.left.size(); ++frame) {
            const float now = gain.next();
            const float left = now * tracks[track].left[frame] + earlier[track].left[frame];
            const float right = now * tracks[track].right[frame] + earlier[track].right[frame];
            out.left[frame] += left;
            out.right[frame] += right;
            levels.tracks[track] = std::max({levels.tracks[track], std::abs(left), std::abs(right)});
        }
    }
    isFirstMix = false;

    limiter.process(out);
    levels.left = loudestIn(out.left);
    levels.right = loudestIn(out.right);
    return levels;
}

} // namespace iconsequence
