#pragma once

#include "synth/mix/HeardEffects.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/TrackBuffers.h"
#include "synth/mix/Tubes.h"

#include <array>
#include <cstddef>

namespace iconsequence {

/// The sound of a TubeDrive. Each track goes through by itself, and what goes through is no longer heard without it.
/// What comes out is about three samples late, less than 0.1 ms. The part of a track that goes past waits as long, or
/// the two would take away some of its highs. Safe on the sound thread.
class TubeDriveEffect {
public:
    /// The share of each track that goes through, from 0 to 1.
    using Amounts = std::array<HeardValue, trackCount>;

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
    static constexpr int mostAtOnce = static_cast<int>(Tubes::mostFrames);
    static constexpr std::size_t tracksInRow = laneCount / 2;
    static constexpr std::size_t rows = trackCount / tracksInRow;

    /// How a track goes through, for each frame of a short stretch.
    struct Way {
        bool isUsed = false;
        std::array<float, mostAtOnce> inside;
        std::array<float, mostAtOnce> amount;
    };

    /// A short stretch of the tracks.
    struct Stretch {
        TrackBlocks tracks;
        std::size_t frames;
        std::array<Way, trackCount> ways;
        std::array<TubeKnobs, mostAtOnce> knobs;
    };

    void moveTo(const Amounts& amounts);
    void letThrough(Stretch& stretch);
    void letThrough(std::size_t row, const Stretch& stretch);
    bool isUsed(std::size_t track) const { return !inside[track].isStill() || inside[track].now() != 0; }

    int moveFrames;
    bool isNew = true;
    bool isIn = false; ///< If not, an amount comes all the way from 0, also while it slides.
    HeardTubeDrive settings = asHeard(TubeDrive{});
    std::array<float, trackCount> full; ///< The level of each track that counts as 0 dB. Lower after turnDown().

    SmoothGain drive;
    SmoothGain tone;
    SmoothGain volume; ///< In decibels.
    TubeKnobs settled;

    /// 1 as soon as anything of a track goes through, because then all of it takes the longer way.
    std::array<SmoothGain, trackCount> inside;
    std::array<SmoothGain, trackCount> amountOf;
    TubeRates rates;
    std::array<Tubes, rows> tubes;
};

} // namespace iconsequence
