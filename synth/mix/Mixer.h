#pragma once

#include "core/model/Song.h"
#include "synth/mix/EffectRack.h"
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

/// Applies MUTE, SOLO and the track volumes, adds the tracks and what comes back from the effects together, applies
/// the master volume and keeps the result at or below -1 dBFS. Safe on the sound thread, apart from the constructor.
class Mixer {
public:
    Mixer(double sampleRate, int mostFrames);

    /// Replaces what is in `out`. All blocks have the same length, `mostFrames` at most. `tracks` get their faders,
    /// and stay like that. `earlier` is what each track still plays of a song that was open before. It has its faders
    /// in it already, so this song leaves it alone. `stepFrames` is the length of a step now, for the effects.
    /// `click` is that of the metronome, for both sides. Only the master volume and the limiter change it, and no
    /// track or effect. When it is empty, there is none.
    Levels mix(const Song& song,
        double stepFrames,
        const TrackBlocks& tracks,
        const TrackBlocks& earlier,
        StereoBlock out,
        std::span<const float> click = {});

    /// What each track is multiplied by now, with the master volume.
    std::array<float, trackCount> faders() const;

    /// Another song is opened. The next mix starts with its settings instead of moving there, and the effects end.
    void leaveSong();

    /// Ends what still comes back from the effects with a short fade.
    void endEffects() { effects.end(); }

    /// Whether the effects have nothing left to play, also not after a gap.
    bool isSilent() const { return effects.isSilent(); }

    /// How many samples late everything comes out, because the limiter looks ahead.
    int delayFrames() const { return limiter.delayFrames(); }

private:
    int gainFrames;
    bool isFirstMix = true;
    std::array<SmoothGain, trackCount> gains;
    EffectRack effects;
    SmoothGain masterGain;
    Limiter limiter;
};

} // namespace iconsequence
