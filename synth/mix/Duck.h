#pragma once

#include "synth/mix/Loudness.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/StereoBlock.h"

#include <span>

namespace iconsequence {

/// Lets echoes or a reverb step back while somebody plays, and come up again in the gaps. Only what comes out of the
/// effect goes through here, so in a gap one hears what would be there anyway.
///
/// It compares the played sound with how loud that has been in the last seconds. So a quiet track does it as well as a
/// loud one, however little of it goes into the effect. Safe on the sound thread.
class Duck {
public:
    explicit Duck(double sampleRateToUse);

    /// Counts for what comes next, in percent. It moves there without a click, or is there at once while the effect is
    /// silent.
    void follow(HeardValue wanted, bool isEffectSilent);

    /// Whether every sample would stay as it is. Nothing need go through here then.
    bool isOff() const { return amount.isStill() && amount.now() == 0; }

    /// Turns the sound of the effect down. `played` is how loud the played sound is in each frame, on its louder side.
    void holdBack(StereoBlock sound, std::span<const float> played);

    /// What is left of the sound of the effect now, from 0 to 1.
    float gain() const { return 1 - amount.now() * held; }

    /// Forgets what was played. What still sounds comes up from where it is. For a silent effect, it is like a new one.
    void startAfresh(bool isEffectSilent);

    /// Whether it has let go completely, as a new one has.
    bool isAtRest() const { return isOff() || (held == 0 && loudness.isNothing()); }

private:
    void listenTo(float level);

    double sampleRate;
    int moveFrames;
    float downStep; ///< The share of the way that one frame takes.
    float upStep;
    float usualStep; ///< In decibels.

    SmoothGain amount;
    Loudness loudness;
    float usual;    ///< The loudest of the last seconds, in decibels.
    float held = 0; ///< From 0, when nobody plays, to 1.
};

/// How loud each frame of a sound is, on its louder side. The louder one of that and of what is in there already stays.
void keepLouder(std::span<float> levels, StereoBlock sound);
void keepLouder(std::span<float> levels, std::span<const float> others);

} // namespace iconsequence
