#pragma once

#include "synth/mix/HeardEffects.h"
#include "synth/mix/MaximizerEffect.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/StereoBlock.h"
#include "synth/mix/WatchedPlaces.h"
#include "synth/voices/Leftovers.h"

namespace iconsequence {

/// The Maximizer of one place in an EffectChain. What goes through it comes out MaximizerEffect::delayFrames() late,
/// also while it is switched off. While another effect stands in the place, or none, the sound goes past it and is not
/// late. It goes over from one to the other without a click. Safe on the sound thread, apart from the constructor.
class MaximizerPlace {
public:
    MaximizerPlace(double sampleRate, int longestEnd);

    /// Counts for what comes next. Null when no Maximizer stands in the place. `startsAfresh` is for a sound that
    /// begins out of silence, and has all of it from its first sample on.
    void follow(const HeardMaximizer* wanted, bool startsAfresh);

    /// Changes the sound where it is. `room` is as long, and nothing of use is left in it.
    void letThrough(StereoBlock sound, StereoBlock room, Squash* shown = nullptr);

    /// `last` is how the sound ends that has gone in so far. While a Maximizer is here, some of that sound still waits,
    /// so it keeps the end for later and leaves nothing in `last`. Otherwise the answer is no.
    bool takeEnd(StereoBlock last);

    /// All that waits here is this much quieter from now on, and what comes will be too.
    void turnDown(float gain);

    void clear();

    /// See EffectChain::beginAgain().
    void beginAgain(bool isInMidSound) { silentFrames = isInMidSound ? 0 : delayFrames; }

    bool isSilent() const { return effect.isSilent() && ends.isEmpty(); }
    /// The same, and it has let go completely.
    bool isAtRest() const { return effect.isAtRest() && ends.isEmpty(); }

private:
    bool isUsed() const { return share.target() != 0 || !share.isStill(); }
    void arrive();
    void countSilence(float left, float right);
    void countSilence(StereoBlock sound);

    int moveFrames;
    int delayFrames; ///< Of the Maximizer.
    MaximizerEffect effect;
    Leftovers ends; ///< Of the sound before it goes in.
    float gainOfEnds = 1;
    SmoothGain share;     ///< Of the sound that comes out of the Maximizer. The rest has gone past it.
    int framesToFill = 0; ///< Until something comes out of it. The share waits for that.
    /// Since the last sample that came in and was not 0, up to all that wait in a Maximizer. Counted in samples,
    /// and not in blocks, or the size of the blocks would change the sound.
    int silentFrames;
};

} // namespace iconsequence
