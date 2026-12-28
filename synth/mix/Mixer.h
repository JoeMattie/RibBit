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

/// What the metronome adds, for both sides. It has a volume of its own, because automation moves the master volume of
/// the song, and the click must not go with it.
struct MetronomeClick {
    std::span<const float> samples; ///< Empty when there is none.
    Volume volume{Volume::highest};
};

/// The settings of the song that plays, or what automation makes of them. Only for the time of one call.
struct MixSettings {
    const std::array<TrackSettings, trackCount>& tracks;
    const EffectPlaces& effects;
    Volume master;
    double stepFrames; ///< The length of a step now, for the effects.
};

/// Applies MUTE, SOLO and the track volumes, adds the tracks and what comes back from the effects together, applies
/// the master volume and keeps the result at or below -1 dBFS. Safe on the sound thread, apart from the constructor.
class Mixer {
public:
    Mixer(double sampleRate, int mostFrames);

    /// Replaces what is in `out`. All blocks have the same length, `mostFrames` at most. `tracks` get their faders and
    /// filters, and stay like that. `earlier` is what each track still plays of a song that was open before. It has its
    /// faders in it already, so the settings leave it alone, and it goes through the filters of its own song. Only
    /// its own volume and the limiter change `click`, and it shows on no track and goes to no effect.
    Levels mix(const MixSettings& settings,
        const TrackBlocks& tracks,
        const TrackBlocks& earlier,
        StereoBlock out,
        const MetronomeClick& click = {});

    /// What each track is multiplied by now, with the master volume.
    std::array<float, trackCount> faders() const;

    /// Another song is opened. The next mix starts with its settings instead of moving there, and the effects end.
    void leaveSong();

    /// The next mix starts with its settings in the same song. The effects ring on, and while they do, the master
    /// volume still moves, because a jump would click.
    void startAfresh();

    /// Ends what still comes back from the effects with a short fade.
    void endEffects() { effects.end(masterGain.now()); }

    /// Whether the effects have nothing left to play, also not after a gap.
    bool isSilent() const { return effects.isSilent(); }

    /// How many samples late everything comes out, because the limiter looks ahead.
    int delayFrames() const { return limiter.delayFrames(); }

private:
    int gainFrames;
    bool isFirstMix = true;
    bool masterJumps = true; ///< In the first mix.
    std::array<SmoothGain, trackCount> gains;
    EffectRack effects;
    SmoothGain masterGain;
    SmoothGain clickGain;
    Limiter limiter;
};

} // namespace iconsequence
