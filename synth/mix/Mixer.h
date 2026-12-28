#pragma once

#include "core/model/Song.h"
#include "synth/mix/Limiter.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/TrackBuffers.h"

#include <array>
#include <span>

namespace iconsequence {

/// The loudest sample in a stretch of sound. 1 is full scale.
struct Levels {
    std::array<float, trackCount> tracks{}; ///< After the track's volume. 0 for a silent track.
    float left = 0;
    float right = 0;
};

/// Where the faders stand, from 0 to 1. Those of a song stand on whole numbers from 0 to 100. While automation moves
/// one, it can be anywhere between them, or a slow fade would end in steps that can be heard.
struct FaderPlaces {
    std::array<float, trackCount> tracks{};
    std::array<bool, trackCount> isSilent{}; ///< By MUTE and SOLO.
    float master = 1;
};

FaderPlaces fadersOf(const std::array<TrackSettings, trackCount>& settings, Volume master);

/// `volume` counts from 0 to 100.
constexpr float placeOfFader(float volume)
{
    return volume / static_cast<float>(Volume::highest);
}

/// What the metronome adds, for both sides. It has a volume of its own, because automation moves the master volume of
/// the song, and the click must not go with it.
struct MetronomeClick {
    std::span<const float> samples; ///< Empty when there is none.
    Volume volume{Volume::highest};
};

/// Applies MUTE, SOLO and the track volumes, adds the tracks together, applies the master volume and keeps the
/// result at or below -1 dBFS. Safe on the sound thread.
class Mixer {
public:
    explicit Mixer(double sampleRate);

    /// Replaces what is in `out`. All blocks have the same length. `earlier` is what each track still plays of
    /// a song that was open before. It has its faders in it already, so `wanted` leaves it alone.
    /// Only its own volume and the limiter change `click`, and it shows on no track.
    Levels mix(const FaderPlaces& wanted,
        const TrackBlocks& tracks,
        const TrackBlocks& earlier,
        StereoBlock out,
        const MetronomeClick& click = {});

    /// What each track is multiplied by now, with the master volume.
    std::array<float, trackCount> faders() const;

    /// The next mix starts with its settings instead of moving there, as when another song is opened.
    void startAfresh() { isFirstMix = true; }

    /// How many samples late everything comes out, because the limiter looks ahead.
    int delayFrames() const { return limiter.delayFrames(); }

private:
    int gainFrames;
    bool isFirstMix = true;
    std::array<SmoothGain, trackCount> gains;
    SmoothGain masterGain;
    SmoothGain clickGain;
    Limiter limiter;
};

} // namespace iconsequence
