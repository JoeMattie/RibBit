#pragma once

#include "synth/mix/RecentPeak.h"

namespace iconsequence {

/// How loud a sound is now, for everything that goes by that. It is the loudest sample of the last 12 ms, so a low tone
/// has one loudness. How fast something follows it is up to that.
///
/// It counts samples and never blocks. Safe on the sound thread.
class Loudness {
public:
    /// `zero` is the level that a person sees as 0 dB in this sound.
    Loudness(double sampleRateToUse, float zero);

    /// Takes the next sample without its sign, of the louder side. A broken one, also one that is not a number, counts
    /// as silence, or it would be the loudest for good.
    void add(float level);

    /// The level that counts as 0 dB. Lower after turnDown().
    float levelOfZero() const { return zeroDecibels; }
    /// 1 is 0 dB.
    float share() const { return loudest / zeroDecibels; }
    /// Endlessly low for silence.
    float decibels() const { return inDecibels; }
    bool isNothing() const { return peak.isNothing(); }

    /// The sound is this much quieter from now on, and counts as loud as before.
    void turnDown(float gain);

    /// Is like a new one, but for what turnDown() has done.
    void forget();

private:
    double sampleRate;
    float zeroDecibels;
    RecentPeak peak;
    float loudest = 0; ///< What `inDecibels` belongs to.
    float inDecibels;
};

} // namespace iconsequence
