#pragma once

#include "core/model/TrackFilter.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/TrackBuffers.h"

#include <array>
#include <cstddef>

namespace iconsequence {

/// The sound of a TrackFilter. Each track goes through it by itself, and what goes through is no longer heard
/// without it. Safe on the sound thread.
class FilterEffect {
public:
    /// The share of each track that goes through, from 0 to 1.
    using Amounts = std::array<float, trackCount>;

    explicit FilterEffect(double sampleRateToUse);

    /// Counts for what comes next. It moves there without a click. A new FilterEffect starts there at once.
    void follow(const TrackFilter& filter, const Amounts& amounts);

    /// All tracks go past it from now on, also without a click.
    void leave();

    /// Changes the tracks where they are.
    void letThrough(const TrackBlocks& tracks);

    /// Turns down what still rings in it, because all tracks are this much quieter from now on.
    void turnDown(float gain);

    /// Whether nothing would come any more without a new sound.
    bool isSilent() const;

private:
    /// One value for each side of each track.
    using Lanes = std::array<float, 2 * trackCount>;

    void moveTo(const Amounts& amounts);
    void set(const TrackFilter& filter);
    void letThrough(const TrackBlocks& tracks, std::size_t start, std::size_t frames);
    void filter(Lanes& sounds, const Lanes& shares);

    double sampleRate;
    int moveFrames;
    bool isNew = true;
    TrackFilter settings;
    std::array<SmoothGain, trackCount> amountOf;

    SmoothGain tuning;       ///< In octaves, or a long way up would be over in its first moment.
    float settledTuning = 0; ///< Where it goes, no longer in octaves.
    SmoothGain damping;
    SmoothGain inputGain;
    std::array<SmoothGain, 3> typeShares; ///< How much of each Type is heard, because a switch would click.

    // What the two halves of the filter remember of the sound so far.
    Lanes first{};
    Lanes second{};
};

} // namespace iconsequence
