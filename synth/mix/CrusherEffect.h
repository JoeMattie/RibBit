#pragma once

#include "synth/mix/Crushers.h"
#include "synth/mix/HeardEffects.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/TrackBuffers.h"
#include "synth/mix/TracksInLanes.h"

namespace iconsequence {

/// The sound of a Crusher. Each track goes through by itself, and what goes through is no longer heard without it. It
/// comes out four samples late, less than 0.1 ms, and the part of a track that goes past waits as long. Safe on the
/// sound thread.
class CrusherEffect {
public:
    /// The share of each track that goes through, from 0 to 1.
    using Amounts = TracksInLanes<Crushers>::Amounts;

    /// For tracks, where a person sees fullLevel as 0 dB.
    explicit CrusherEffect(double sampleRateToUse);
    CrusherEffect(double sampleRateToUse, float levelOfZero);

    /// Counts for what comes next. Tone, Clean bass, Volume and the amounts move there without a click. Bits, Rate and
    /// Jitter go in steps, because that is how an old console sounds. A new CrusherEffect starts there at once.
    void follow(const HeardCrusher& crusher, const Amounts& amounts);

    /// All tracks go past it from now on, also without a click.
    void leave();

    /// Is at once where it was going. That clicks while anything sounds in it.
    void arrive();

    /// Changes the tracks where they are. One that does not go through needs no samples.
    void letThrough(const TrackBlocks& tracks);

    /// Each track is this much quieter from now on, and it makes them as rough as before.
    void turnDown(const std::array<float, trackCount>& gains);

    /// If not, nobody can hear what changes in it.
    bool isAnyUsed() const;

    /// Whether nothing would come any more without a new sound.
    bool isSilent() const;

private:
    void set(const HeardCrusher& wanted);
    void followBass(HeardValue wanted);
    CrusherKnobs knobsNow() const;

    TracksInLanes<Crushers> way;
    HeardCrusher settings;
    int bits;
    int hertz;
    float jitter = 0; ///< In percent. At the highest Rate every sample counts, so there is nothing to shake.
    bool isPlain = false; ///< With Bits and Rate at their highest, there is nothing to crush.
    SmoothGain tone;
    SmoothGain volume;       ///< In decibels.
    SmoothGain cleanBass;    ///< 1 when it is on.
    SmoothGain splitOctaves; ///< Its frequency, as in BassSplit::Point::at().
    CrusherKnobs settled;
};

} // namespace iconsequence
