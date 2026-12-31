#pragma once

#include "synth/mix/Fuzzes.h"
#include "synth/mix/HeardEffects.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/TrackBuffers.h"
#include "synth/mix/TracksInLanes.h"
#include "synth/mix/WatchedSound.h"

namespace iconsequence {

/// The sound of a Fuzz. Each track goes through by itself, and what goes through is no longer heard without it. What
/// comes out is about three samples late, less than 0.1 ms, and the part of a track that goes past waits as long. Safe
/// on the sound thread.
class FuzzEffect {
public:
    /// The share of each track that goes through, from 0 to 1.
    using Amounts = TracksInLanes<Fuzzes>::Amounts;

    /// For tracks, where a person sees fullLevel as 0 dB.
    explicit FuzzEffect(double sampleRateToUse);
    FuzzEffect(double sampleRateToUse, float levelOfZero);

    /// Counts for what comes next. It moves there without a click. A new FuzzEffect starts there at once.
    void follow(const HeardFuzz& fuzz, const Amounts& amounts);

    /// All tracks go past it from now on, also without a click.
    void leave();

    /// Is at once where it was going. That clicks while anything sounds in it.
    void arrive();

    /// Changes the tracks where they are. One that does not go through needs no samples.
    void letThrough(const TrackBlocks& tracks, SoundToScreen screen = {});
    bool hasLeft() const { return way.hasLeft(); }

    /// Each track is this much quieter from now on, and it cuts them as hard as before.
    void turnDown(const std::array<float, trackCount>& gains);

    /// If not, nobody can hear what changes in it.
    bool isAnyUsed() const;

    /// Whether nothing would come any more without a new sound.
    bool isSilent() const;

private:
    bool isStill() const;
    FuzzKnobs knobsNow() const;

    TracksInLanes<Fuzzes> way;
    HeardFuzz settings = asHeard(Fuzz{});

    SmoothGain drive;
    SmoothGain fuzz;
    SmoothGain tone;
    SmoothGain volume; ///< In decibels.
    SmoothGain octave;
    SmoothGain starve;
    FuzzKnobs settled;
};

} // namespace iconsequence
