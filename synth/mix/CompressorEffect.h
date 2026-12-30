#pragma once

#include "synth/mix/HeardEffects.h"
#include "synth/mix/Loudness.h"
#include "synth/mix/Sidechains.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/TrackBuffers.h"
#include "synth/mix/WatchedCompressor.h"
#include "synth/mix/WatchedPlaces.h"

#include <array>
#include <cstddef>

namespace iconsequence {

/// The sound of a Compressor. It goes by the sum of all that goes through, and turns all of it down by the same amount.
/// So a bass makes room for a kick, and a sound stays where it is between left and right. With a Sidechain, it goes by
/// that track instead.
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

    /// Changes the tracks where they are. `shown` and `watched` are for the screen, and change nothing of it: `shown`
    /// gets how much, and `watched` how loud it is what decides, and what comes out. `sidechains` are for these frames.
    /// The track that it listens to is silent when it is not in there.
    void letThrough(const TrackBlocks& tracks,
        Squash* shown = nullptr,
        WatchedCompressor* watched = nullptr,
        const Sidechains& sidechains = {});

    /// All tracks are this much quieter from now on, and it squashes them as much as before.
    void turnDown(float gain);

    /// Forgets how much it squashes, and has its settings at once, as a new one does. The amounts still take their way.
    /// Only for a moment when nothing sounds in it, or it would click.
    void startAfresh();

    /// Is at once where it was going, also with the amounts. That clicks while anything goes through a track.
    void arrive();

    /// Whether nothing has gone into it for 12 ms. It cannot tell while it listens to another track.
    bool hearsNothing() const { return !hasSidechain() && shareBefore.isStill() && loudness.isNothing() && isHpSilent(); }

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
        WatchedCompressor* watched,
        const Sidechains& sidechains);
    bool hasSidechain() const { return settings.sidechain.value() > 0; }
    bool isAutoGainUsed() const { return !autoGain.isStill() || autoGain.now() != 0; }
    bool isBassCutUsed() const { return !bassCutShare.isStill() || bassCutShare.now() != 0; }
    bool isHpSilent() const { return hpFirst[0] == 0 && hpFirst[1] == 0 && hpSecond[0] == 0 && hpSecond[1] == 0; }
    void clearHp()
    {
        hpFirst = {};
        hpSecond = {};
    }
    float highPassedLevel(float detLeft, float detRight);
    float changeFor(float level);
    float squash(float level);
    /// `share` is that of squashedBefore.
    float squashNow(float share) const { return squashed + share * (squashedBefore - squashed); }
    bool hasLetGo() const { return squashed == 0 && loudness.isNothing() && isHpSilent(); }

    double sampleRate;
    int moveFrames;
    bool isNew = true;
    bool isIn = false; ///< Until leave().
    HeardCompressor settings = asHeard(Compressor{});
    std::array<SmoothGain, trackCount> amountOf;

    SmoothGain threshold;      ///< In decibels.
    SmoothGain strength;       ///< The share of the decibels over the threshold that goes away.
    SmoothGain gain;           ///< No longer in decibels.
    SmoothGain autoGain;       ///< Share of |Threshold| * (1 - 1 / Ratio) added as makeup gain.
    SmoothGain mix;            ///< The share of what is squashed.
    SmoothGain bassCutShare;   ///< 0 when Off, 1 when On.
    SmoothGain bassCutOctaves; ///< In octaves of tan(pi * fc / sampleRate), so it slides evenly for the ear.
    float settledBassCutG = 0; ///< Where bassCutOctaves goes, no longer in octaves.
    float attackStep = 0;      ///< The share of the way that one frame takes.
    float releaseRest = 0;     ///< The share of the way that is left after one frame.

    std::array<float, 2> hpFirst{};  ///< 12 dB/oct SVF high-pass state for detector left and right.
    std::array<float, 2> hpSecond{};
    Loudness loudness;  ///< Of what decides.
    float squashed = 0; ///< In decibels. It rises with Attack and falls with Release.

    // Another Sidechain can be much louder than what decided so far, and the shortest Attack would click then.
    float squashedBefore = 0;
    SmoothGain shareBefore; ///< How much that still counts. It goes from 1 to 0.
};

} // namespace iconsequence
