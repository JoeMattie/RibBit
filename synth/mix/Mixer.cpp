#include "synth/mix/Mixer.h"

#include "core/playback/SilentTracks.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

namespace {

constexpr double gainSeconds = 0.02;

/// Makes eight square waves at full velocity, with the faders where they start, just fit below full scale.
constexpr float headroom = 0.3125f;

float shareOf(Volume volume)
{
    return static_cast<float>(volume.value()) / static_cast<float>(Volume::highest);
}

float loudestIn(std::span<const float> samples)
{
    float loudest = 0;
    for (const float sample : samples)
        loudest = std::max(loudest, std::abs(sample));
    return loudest;
}

} // namespace

Mixer::Mixer(double sampleRate, int mostFrames)
    : gainFrames(static_cast<int>(gainSeconds * sampleRate)), effects(sampleRate, mostFrames), limiter(sampleRate)
{
}

void Mixer::leaveSong()
{
    effects.leaveSong(masterGain.now());
    startAfresh();
}

void Mixer::startAfresh()
{
    isFirstMix = true;
    masterJumps = !effects.isRinging();
}

std::array<float, trackCount> Mixer::faders() const
{
    std::array<float, trackCount> now{};
    std::ranges::transform(
        gains, now.begin(), [this](const SmoothGain& gain) { return gain.now() * masterGain.now(); });
    return now;
}

Levels Mixer::mix(const MixSettings& settings,
    const TrackBlocks& tracks,
    const TrackBlocks& earlier,
    StereoBlock out,
    const MetronomeClick& click)
{
    const auto follow = [this](SmoothGain& gain, float wanted, bool jumps) {
        if (jumps)
            gain.jumpTo(wanted);
        else
            gain.moveTo(wanted, gainFrames);
    };

    const std::array<bool, trackCount> isSilent = silentTracks(settings.tracks);
    for (std::size_t track = 0; track < tracks.size(); ++track) {
        SmoothGain& gain = gains[track];
        follow(gain, isSilent[track] ? 0.0f : headroom * shareOf(settings.tracks[track].volume), isFirstMix);
        for (std::size_t frame = 0; frame < out.left.size(); ++frame) {
            const float now = gain.next();
            tracks[track].left[frame] *= now;
            tracks[track].right[frame] *= now;
        }
    }
    effects.filter(tracks, earlier, settings.effects, settings.tracks);

    out.clear();
    Levels levels;
    for (std::size_t track = 0; track < tracks.size(); ++track) {
        for (std::size_t frame = 0; frame < out.left.size(); ++frame) {
            const float left = tracks[track].left[frame];
            const float right = tracks[track].right[frame];
            out.left[frame] += left;
            out.right[frame] += right;
            levels.tracks[track] = std::max({levels.tracks[track],
                std::abs(left + earlier[track].left[frame]),
                std::abs(right + earlier[track].right[frame])});
        }
    }
    effects.addTo(out, tracks, settings.effects, settings.tracks, settings.stepFrames);
    follow(masterGain, shareOf(settings.master), isFirstMix && masterJumps);
    for (std::size_t frame = 0; frame < out.left.size(); ++frame) {
        const float now = masterGain.next();
        out.left[frame] *= now;
        out.right[frame] *= now;
        for (const StereoBlock& track : earlier) {
            out.left[frame] += track.left[frame];
            out.right[frame] += track.right[frame];
        }
    }
    effects.addEndsTo(out);
    follow(clickGain, shareOf(click.volume), isFirstMix);
    for (std::size_t frame = 0; frame < out.left.size(); ++frame) {
        const float now = clickGain.next(); // Also without a click, so that the next one has the right volume.
        if (click.samples.empty())
            continue;
        out.left[frame] += now * click.samples[frame];
        out.right[frame] += now * click.samples[frame];
    }
    isFirstMix = false;

    limiter.process(out);
    levels.left = loudestIn(out.left);
    levels.right = loudestIn(out.right);
    return levels;
}

} // namespace iconsequence
