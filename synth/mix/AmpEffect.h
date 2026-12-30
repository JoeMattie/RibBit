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
    struct Amplifier {
        AmpVoicing voicing{};
        int number = 0;   ///< As in AmpPair.
        float makeup = 0; ///< In decibels. When Gain falls far, it takes a little longer.
    };

    AmpVoicing wantedVoicing() const { return {settings.model, settings.box, settings.mic}; }
    bool isStill() const;
    void bringIn(AmpVoicing voicing);
    AmpPair knobsNow() const;

    TracksInLanes<Amps> way;
    HeardAmp settings = asHeard(Amp{});

    SmoothGain gain;
    SmoothGain bass;
    SmoothGain mid;
    SmoothGain treble;
    SmoothGain volume;    ///< In decibels.
    SmoothGain sweetSpot; ///< In octaves, so that it slides evenly for the ear.
    float mostRise;       ///< Of the makeup in one frame.

    /// Another model fades in beside the one before. If the numbers of its design slid over there instead, a sound
    /// could get very loud on the way.
    std::array<Amplifier, 2> amplifiers;
    std::size_t current = 0;
    SmoothGain shareOfSecond;
    AmpPair settled;
};

} // namespace iconsequence
