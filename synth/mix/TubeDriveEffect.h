#pragma once

#include "synth/mix/HeardEffects.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/TrackBuffers.h"
#include "synth/mix/TracksInLanes.h"
#include "synth/mix/Tubes.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace iconsequence {

/// The sound of a TubeDrive. Each track goes through by itself, and what goes through is no longer heard without it.
/// What comes out is about three samples late, less than 0.1 ms. The part of a track that goes past waits as long, or
/// the two would take away some of its highs. Safe on the sound thread.
class TubeDriveEffect {
public:
    /// The share of each track that goes through, from 0 to 1.
    using Amounts = TracksInLanes<Tubes>::Amounts;

    /// For tracks, where a person sees fullLevel as 0 dB.
    explicit TubeDriveEffect(double sampleRateToUse);
    TubeDriveEffect(double sampleRateToUse, float levelOfZero);

    /// Counts for what comes next. It moves there without a click. A new TubeDriveEffect starts there at once.
    void follow(const HeardTubeDrive& drive, const Amounts& amounts);

    /// All tracks go past it from now on, also without a click.
    void leave();

    /// Is at once where it was going. That clicks while anything sounds in it.
    void arrive();

    /// Changes the tracks where they are. One that does not go through needs no samples.
    void letThrough(const TrackBlocks& tracks);

    /// Each track is this much quieter from now on, and it makes them as dirty as before.
    void turnDown(const std::array<float, trackCount>& gains);

    /// If not, nobody can hear what changes in it.
    bool isAnyUsed() const;

    /// Whether nothing would come any more without a new sound.
    bool isSilent() const;

private:
    struct ModeSlot {
        TubeDrive::Mode mode = TubeDrive::Mode::tube;
        std::uint64_t number = 0;
    };

    void followBass(HeardValue wanted);
    bool isStill() const;
    void bringIn(TubeDrive::Mode mode);
    TubePair knobsNow() const;

    TracksInLanes<Tubes> way;
    HeardTubeDrive settings = asHeard(TubeDrive{});

    SmoothGain drive;
    SmoothGain tone;
    SmoothGain volume;       ///< In decibels.
    SmoothGain cleanBass;    ///< 1 when Clean bass is on.
    SmoothGain splitOctaves; ///< Its frequency, as in BassSplit::Point::at().
    SmoothGain shareOfSecond;
    std::array<ModeSlot, 2> slots{};
    std::size_t current = 0;
    TubePair settled;
};

} // namespace iconsequence
