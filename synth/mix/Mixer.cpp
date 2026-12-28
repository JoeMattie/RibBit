#include "synth/mix/Mixer.h"

#include "core/playback/SilentTracks.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

namespace {

constexpr double gainSeconds = 0.02;

/// Makes eight square waves at full velocity, with the faders where they start, just fit below full scale.
constexpr float headroom = 0.3125f;

/// Half a number. A person moves a fader by a whole one at least, so only a slide of automation makes smaller moves.
constexpr float smallMove = placeOfFader(0.5f);
constexpr int framesOfSmallMove = 64;

float placeOf(Volume volume)
{
    return placeOfFader(static_cast<float>(volume.value()));
}

float loudestIn(std::span<const float> samples)
{
    float loudest = 0;
    for (const float sample : samples)
        loudest = std::max(loudest, std::abs(sample));
    return loudest;
}

} // namespace

FaderPlaces fadersOf(const std::array<TrackSettings, trackCount>& settings, Volume master)
{
    FaderPlaces places{.isSilent = silentTracks(settings), .master = placeOf(master)};
    std::ranges::transform(
        settings, places.tracks.begin(), [](const TrackSettings& track) { return placeOf(track.volume); });
    return places;
}

Mixer::Mixer(double sampleRate) : gainFrames(static_cast<int>(gainSeconds * sampleRate)), limiter(sampleRate) {}

std::array<float, trackCount> Mixer::faders() const
{
    std::array<float, trackCount> now{};
    std::ranges::transform(
        gains, now.begin(), [this](const SmoothGain& gain) { return gain.now() * masterGain.now(); });
    return now;
}

Levels Mixer::mix(const FaderPlaces& wanted,
    const TrackBlocks& tracks,
    const TrackBlocks& earlier,
    StereoBlock out,
    const MetronomeClick& click)
{
    const auto follow = [this](SmoothGain& gain, float target, float open = 1) {
        if (isFirstMix)
            gain.jumpTo(target);
        else if (std::abs(target - gain.target()) < open * smallMove)
            gain.followTo(target, framesOfSmallMove);
        else
            gain.moveTo(target, gainFrames);
    };

    out.clear();
    Levels levels;
    for (std::size_t track = 0; track < tracks.size(); ++track) {
        SmoothGain& gain = gains[track];
        follow(gain, wanted.isSilent[track] ? 0.0f : headroom * wanted.tracks[track], headroom);
        for (std::size_t frame = 0; frame < out.left.size(); ++frame) {
            const float now = gain.next();
            const float left = now * tracks[track].left[frame];
            const float right = now * tracks[track].right[frame];
            out.left[frame] += left;
            out.right[frame] += right;
            levels.tracks[track] = std::max({levels.tracks[track],
                std::abs(left + earlier[track].left[frame]),
                std::abs(right + earlier[track].right[frame])});
        }
    }
    follow(masterGain, wanted.master);
    for (std::size_t frame = 0; frame < out.left.size(); ++frame) {
        const float now = masterGain.next();
        out.left[frame] *= now;
        out.right[frame] *= now;
        for (const StereoBlock& track : earlier) {
            out.left[frame] += track.left[frame];
            out.right[frame] += track.right[frame];
        }
    }
    follow(clickGain, placeOf(click.volume));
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
