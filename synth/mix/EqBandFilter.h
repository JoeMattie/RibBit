#pragma once

#include "core/model/Pattern.h"
#include "synth/mix/EqDesign.h"
#include "synth/mix/SmoothGain.h"

#include <array>
#include <cstddef>
#include <span>

namespace iconsequence {

/// One band of an EqEffect, for all tracks at once. It works in steps of a few frames and designs its filter anew for
/// each step in which something moves. Between two designs it goes in a straight line.
class EqBandFilter {
public:
    static constexpr std::size_t framesInStep = 16;

    /// One value for each side of each track.
    using Lanes = std::array<float, 2 * trackCount>;

    EqBandFilter(int bandNumber, double sampleRateToUse);

    /// Counts from the next step on. `atOnce` leaves out the way there.
    void follow(const HeardEqBand& wanted, bool atOnce);

    /// Call this before the first frame of each step.
    void beginStep(const Lanes& isUsed);

    /// Whether it changes anything in this step.
    bool isAtWork() const { return works; }

    /// Goes through frames that lie in one step. `first` is the number of the first one in it.
    void letThrough(std::span<Lanes> frames, std::size_t first);

    void turnDown(float gain);
    bool isSilent() const;

private:
    bool isStill() const;
    bool changesSound() const;
    void arrive();
    EqCoefficients design(double octaves, double decibels, double octavesOfQ) const;
    void forgetSilence(const Lanes& isUsed);

    int number;
    double sampleRate;
    int stepsOfMove;

    HeardEqBand settings;
    SmoothGain tuning; ///< In octaves, as one hears it.
    SmoothGain gain;   ///< In decibels.
    SmoothGain width;  ///< Q in octaves.
    SmoothGain change; ///< From 0 to 1 after another type was chosen.
    EqCoefficients typeBefore;

    EqCoefficients begin; ///< Of this step
    EqCoefficients end;
    bool moves = false;
    bool works = false;

    // What the two halves of the filter remember of the sound so far.
    Lanes first{};
    Lanes second{};
};

} // namespace iconsequence
