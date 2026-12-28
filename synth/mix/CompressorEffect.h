#pragma once

#include "synth/mix/HeardEffects.h"
#include "synth/mix/RecentPeak.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/TrackBuffers.h"
#include "synth/mix/WatchedCompressor.h"

#include <array>
#include <cstddef>

namespace iconsequence {

/// How many decibels a compressor takes away. Its Gain does not count.
struct Squash {
    float most = 0; ///< While a block went through.
    float last = 0; ///< At its end.
};

/// The sound of a Compressor. It goes by the sum of all that goes through, and turns all of it down by the same amount.
/// So a bass makes room for a kick, and a sound stays where it is between left and right.
///
/// Where it does nothing, it gives back the exact samples. It holds no sound, and nothing comes later than before. Safe
/// on the sound thread.
class CompressorEffect {
public:
    /// The share of each track that goes through, from 0 to 1. Only that share counts for the sum.
    using Amounts = std::array<HeardValue, trackCount>;

    /// For tracks, where a person sees fullLevel as 0 dB.
    explicit CompressorEffect(double sampleRateToUse);
    CompressorEffect(double sampleRateToUse, float levelOfZero);

    /// Counts for what comes next. It moves there without a click. A new CompressorEffect starts there at once.
    void follow(const HeardCompressor& compressor, const Amounts& amounts);

    /// All tracks go past it from now on, also without a click.
    void leave();

    /// Changes the tracks where they are. The last two are for the screen, and change nothing of it: `shown` gets how
    /// much, and `watched` what goes through.
    void letThrough(const TrackBlocks& tracks, Squash* shown = nullptr, WatchedCompressor* watched = nullptr);

    /// All tracks are this much quieter from now on, and it squashes them as much as before.
    void turnDown(float gain);

    /// Forgets how much it squashes, and has its settings at once, as a new one does. The amounts still take their way.
    /// Only for a moment when nothing sounds in it, or it would click.
    void startAfresh();

    /// Is at once where it was going, also with the amounts. That clicks while anything goes through a track.
    void arrive();

    /// Whether nothing has gone into it for 12 ms.
    bool hearsNothing() const { return peak.isNothing(); }

    /// Whether it would squash the next sound just as a new one does.
    bool isAtRest() const;

private:
    void moveTo(const Amounts& amounts);
    void set(const HeardCompressor& wanted);
    void arriveAtSettings();
    void letThrough(const TrackBlocks& tracks,
        std::size_t start,
        std::size_t frames,
        Squash* shown,
        WatchedCompressor* watched);
    float changeFor(float level);
    float squash(float level);

    double sampleRate;
    int moveFrames;
    bool isNew = true;
    bool isIn = false; ///< Until leave().
    HeardCompressor settings = asHeard(Compressor{});
    std::array<SmoothGain, trackCount> amountOf;

    SmoothGain threshold;  ///< In decibels.
    SmoothGain strength;   ///< The share of the decibels over the threshold that goes away.
    SmoothGain gain;       ///< No longer in decibels.
    float attackStep = 0;  ///< The share of the way that one frame takes.
    float releaseRest = 0; ///< The share of the way that is left after one frame.

    float zeroDecibels; ///< The level that counts as 0 dB. Lower after turnDown().
    RecentPeak peak;
    float measured = 0; ///< The peak that `decibels` belongs to.
    float decibels = 0;
    float squashed = 0; ///< In decibels. It rises with Attack and falls with Release.
};

} // namespace iconsequence
