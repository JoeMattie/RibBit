#pragma once

#include "synth/mix/Headroom.h"
#include "synth/mix/HeardValue.h"
#include "synth/mix/RecentPeak.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/TrackBuffers.h"

#include <array>
#include <cstddef>

namespace iconsequence {

/// The settings of a compressor as they are heard now.
struct HeardCompressor {
    HeardValue threshold{-12}; ///< In decibels. At 0, a sound reaches fullLevel.
    HeardValue ratio{4};       ///< At 4, a quarter of the decibels over the threshold is left. At 1, all of them.
    HeardValue attack{10};     ///< In milliseconds. After this time, it has gone about two thirds of the way.
    HeardValue release{150};   ///< The same for the way back.
    HeardValue gain{0};        ///< In decibels. It makes up for what was squashed.

    friend bool operator==(const HeardCompressor&, const HeardCompressor&) = default;
};

/// Squashes what is louder than the threshold. It goes by the sum of all that goes through, and turns all of it down by
/// the same amount. So a bass makes room for a kick, and a sound stays where it is between left and right.
///
/// Where it does nothing, it gives back the exact samples. It holds no sound, and nothing comes later than before. Safe
/// on the sound thread.
class CompressorEffect {
public:
    /// The share of each track that goes through, from 0 to 1. Only that share counts for the sum.
    using Amounts = std::array<HeardValue, trackCount>;

    explicit CompressorEffect(double sampleRateToUse);

    /// Counts for what comes next. It moves there without a click. A new CompressorEffect starts there at once.
    void follow(const HeardCompressor& compressor, const Amounts& amounts);

    /// All tracks go past it from now on, also without a click.
    void leave();

    /// Changes the tracks where they are.
    void letThrough(const TrackBlocks& tracks);

    /// All tracks are this much quieter from now on, and it squashes them as much as before.
    void turnDown(float gain);

private:
    void moveTo(const Amounts& amounts);
    void set(const HeardCompressor& compressor);
    void letThrough(const TrackBlocks& tracks, std::size_t start, std::size_t frames);
    float changeFor(float level);
    float squash(float level);
    bool isAtRest() const;

    double sampleRate;
    int moveFrames;
    bool isNew = true;
    bool isIn = false; ///< Until leave().
    HeardCompressor settings;
    std::array<SmoothGain, trackCount> amountOf;

    SmoothGain threshold;  ///< In decibels.
    SmoothGain strength;   ///< The share of the decibels over the threshold that goes away.
    SmoothGain gain;       ///< No longer in decibels.
    float attackStep = 0;  ///< The share of the way that one frame takes.
    float releaseRest = 0; ///< The share of the way that is left after one frame.

    float zeroDecibels = fullLevel; ///< Lower after turnDown().
    RecentPeak peak;
    float measured = 0; ///< The peak that `decibels` belongs to.
    float decibels = 0;
    float wanted = 0;   ///< In decibels. It rises at once and falls with Release.
    float squashed = 0; ///< In decibels. It goes after `wanted` with Attack.
};

} // namespace iconsequence
