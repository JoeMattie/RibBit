#pragma once

#include "synth/mix/HeardValue.h"
#include "synth/mix/Loudness.h"
#include "synth/mix/SmoothGain.h"

namespace iconsequence {

/// Moves the cutoff of a filter with the loudness of a sound, like a wah that plays itself. It opens at once and closes
/// softly. Up to -40 dB it stays where it is, and from there it opens evenly with each decibel up to -6 dB.
///
/// It counts samples, so blocks of any size give the same. Safe on the sound thread.
class FilterFollower {
public:
    /// `zeroDecibels` is the level that a person sees as 0 dB in this sound.
    FilterFollower(double sampleRateToUse, float zeroDecibels);

    /// Follow in percent. It moves there without a click.
    void follow(HeardValue percent);

    /// Is at once where it was going, and has heard nothing yet.
    void arrive();

    /// Whether it moves the cutoff at all.
    bool isUsed() const { return !amount.isStill() || amount.now() != 0; }

    /// How many octaves it moves the cutoff up in this frame, for a sound of this level on its louder side.
    float next(float level);

    /// The level that counts as 0 dB. Lower after turnDown().
    float levelOfZero() const { return loudness.levelOfZero(); }

    /// The sound is this much quieter from now on, and counts as loud as before.
    void turnDown(float gain) { loudness.turnDown(gain); }

    /// Nobody hears it now, so it is closed when somebody does again.
    void rest();

    bool isAtRest() const { return opening == 0 && loudness.isNothing(); }

private:
    int moveFrames;
    float openStep; ///< The share of the way that one frame takes.
    float closeStep;
    SmoothGain amount; ///< In octaves. Less than 0 closes the filter.
    Loudness loudness;
    float opening = 0; ///< From 0 to 1.
};

} // namespace iconsequence
