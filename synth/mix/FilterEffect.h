#pragma once

#include "synth/mix/HeardEffects.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/TrackBuffers.h"
#include "synth/mix/WatchedSound.h"

#include <array>
#include <cstddef>

namespace iconsequence {

/// The sound of a TrackFilter. Each track goes through it by itself, and what goes through is no longer heard
/// without it. Safe on the sound thread.
class FilterEffect {
public:
    /// The share of each track that goes through, from 0 to 1.
    using Amounts = std::array<HeardValue, trackCount>;

    explicit FilterEffect(double sampleRateToUse);

    /// Counts for what comes next. It moves there without a click. A new FilterEffect starts there at once.
    void follow(const HeardFilter& filter, const Amounts& amounts);

    /// All tracks go past it from now on, also without a click.
    void leave();
    /// Whether it has left, or never came. What still goes through it is on its way out.
    bool hasLeft() const { return !isIn; }

    /// Is at once where it was going. That clicks while anything sounds in it.
    void arrive();

    /// Changes the tracks where they are. `watched` gets what comes out of it, if it is on screen.
    void letThrough(const TrackBlocks& tracks, WatchedSound* watched = nullptr);

    /// Turns down what still rings in it, because each track is this much quieter from now on.
    void turnDown(const std::array<float, trackCount>& gains);

    /// Whether nothing would come any more without a new sound.
    bool isSilent() const;

private:
    /// One value for each side of each track.
    using Lanes = std::array<float, 2 * trackCount>;

    void moveTo(const Amounts& amounts);
    void set(const HeardFilter& filter);
    void letThrough(const TrackBlocks& tracks, std::size_t start, std::size_t frames, WatchedSound* watched);
    bool isMoving() const;
    void filter(Lanes& sounds, const Lanes& shares);

    double sampleRate;
    int moveFrames;
    bool isNew = true;
    bool isIn = false; ///< If not, an amount comes all the way from 0, also while it slides.
    HeardFilter settings = asHeard(TrackFilter{});
    std::array<SmoothGain, trackCount> amountOf;

    SmoothGain tuning;       ///< In octaves, or a long way up would be over in its first moment.
    float settledTuning = 0; ///< Where it goes, no longer in octaves.
    SmoothGain damping;
    SmoothGain inputGain;
    SmoothGain outputGain; ///< The Gain of the filter, no longer in decibels.
    std::array<SmoothGain, 3> typeShares; ///< How much of each Type is heard, because a switch would click.

    // What the two halves of the filter remember of the sound so far.
    Lanes first{};
    Lanes second{};
};

} // namespace iconsequence
