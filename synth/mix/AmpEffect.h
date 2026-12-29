#pragma once

#include "synth/mix/Amps.h"
#include "synth/mix/HeardEffects.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/TrackBuffers.h"
#include "synth/mix/TracksInLanes.h"

#include <array>

namespace iconsequence {

/// The sound of an Amp. Each track goes through an amp of its own, and what goes through is no longer heard without it.
/// Safe on the sound thread.
class AmpEffect {
public:
    /// The share of each track that goes through, from 0 to 1.
    using Amounts = TracksInLanes<Amps>::Amounts;

    /// For tracks, where a person sees fullLevel as 0 dB.
    explicit AmpEffect(double sampleRateToUse);
    AmpEffect(double sampleRateToUse, float levelOfZero);

    /// Counts for what comes next. It moves there without a click. A new AmpEffect starts there at once.
    void follow(const HeardAmp& amp, const Amounts& amounts);

    /// All tracks go past it from now on, also without a click.
    void leave();

    /// Is at once where it was going. That clicks while anything sounds in it.
    void arrive();

    /// Changes the tracks where they are. One that does not go through needs no samples. `loudest` rises to the loudest
    /// sample that comes out of one of the amps, without what goes past it, and changes nothing of the sound.
    void letThrough(const TrackBlocks& tracks, float* loudest = nullptr);

    /// Each track is this much quieter from now on, and it makes them as dirty as before.
    void turnDown(const std::array<float, trackCount>& gains);

    /// If not, nobody can hear what changes in it.
    bool isAnyUsed() const;

    /// Whether nothing would come any more without a new sound.
    bool isSilent() const;

private:
    bool isStill() const;
    AmpKnobs knobsNow() const;

    TracksInLanes<Amps> way;
    HeardAmp settings = asHeard(Amp{});

    SmoothGain gain;
    SmoothGain bass;
    SmoothGain mid;
    SmoothGain treble;
    SmoothGain volume;    ///< In decibels.
    SmoothGain sweetSpot; ///< In octaves, so that it slides evenly for the ear.
    float makeup;         ///< In decibels too. When Gain falls far, it takes a little longer.
    float mostRise;       ///< Of that in one frame.
    AmpKnobs settled;
};

} // namespace iconsequence
