#pragma once

#include "core/model/Pattern.h"
#include "synth/mix/EqDesign.h"
#include "synth/mix/Loudness.h"
#include "synth/mix/SmoothGain.h"

#include <array>
#include <cstddef>
#include <span>

namespace iconsequence {

/// One band of an EqEffect, for all tracks at once. It works in steps of a few frames and designs its filters anew for
/// each step in which something moves. Between two designs it goes in a straight line.
class EqBandFilter {
public:
    static constexpr std::size_t framesInStep = 16;

    /// One value for each side of each track.
    using Lanes = std::array<float, 2 * trackCount>;
    /// The same for the first two tracks. A processor does four values at once, so fewer would save nothing.
    using FewLanes = std::array<float, 4>;
    /// Left and right of all tracks summed together, for Threshold.
    using StereoFrame = std::array<float, 2>;

    EqBandFilter(int bandNumber, double sampleRateToUse);
    EqBandFilter(int bandNumber, double sampleRateToUse, float levelOfZero);

    /// Counts from the next step on. `atOnce` leaves out the way there. A value outside its range counts as the nearest
    /// one in it.
    void follow(const HeardEqBand& asked, bool atOnce);

    /// Leaves out the rest of the way.
    void arrive();

    /// Call this before the first frame of each step. `loudestBefore` is what went into the first band in the step
    /// before, and `liftAfter` is how much louder the bands after this one can make a tone. From `laneCount` on, no
    /// lane is in use now, and none was in the step before.
    void beginStep(const Lanes& isUsed, const Lanes& loudestBefore, float liftAfter, std::size_t laneCount);

    /// The step before ends after this many frames, and what moves goes on from there.
    void cutStep(std::size_t frames);

    /// About how much louder it can make a tone, and never less than 1.
    float mostLift() const { return isAtWork() ? lift : 1.0f; }

    /// Whether it changes anything in this step.
    bool isAtWork() const { return countNow > 0; }
    /// Whether this band needs the sum of all tracks in this step, because Threshold is in use or letting go.
    bool listens() const { return listensNow; }
    /// How far this band is reacting right now, from 0 (resting at 0 dB) to 1 (at full Gain).
    float reactionNow() const { return reaction; }

    /// Goes through frames that lie in one step. `first` is the number of the first one in it. They are Lanes, or
    /// FewLanes while no other lane is in use. `incoming` is the sum of all tracks before any band, or empty when
    /// listens() is false. `peakReaction` rises to the highest reaction in these frames when given.
    template <typename Frame>
    void letThrough(std::span<Frame> frames,
        std::size_t first,
        std::span<const StereoFrame> incoming = {},
        float* peakReaction = nullptr);

    void turnDown(const std::array<float, trackCount>& gains, float overallGain);
    void startAfresh();
    bool isSilent() const;
    bool isAtRest() const;

private:
    bool isStill() const;
    bool isThresholdOn() const;
    bool changesSound() const;
    std::size_t filtersInUse() const;
    EqFilters design(double octaves, double decibels, double octavesOfQ, double shiftNow) const;
    void tuneThoseThatComeIn();
    void goTo(const EqFilters& wanted, float shareOfChange);
    void setMidSide(bool want);
    void updateEnvelopeSpeed(double hertz);
    void forgetDetector();

    /// One of those that the sound goes through.
    struct Filter {
        template <typename Frame>
        void letThrough(std::span<Frame> frames, std::size_t firstFrame, bool isMoving);
        void forgetSilence(
            const Lanes& isUsed, const Lanes& loudestBefore, float liftAfter, std::size_t laneCount, bool isMidSide);
        void forget();
        bool isSilent() const;

        EqCoefficients beforeChange; ///< Of the type or the slope.
        EqCoefficients begin;        ///< Of this step
        EqCoefficients end;

        // What the two halves of the filter remember of the sound so far.
        Lanes first{};
        Lanes second{};
        bool isEmpty = true; ///< Then both are 0, and nobody has to look.
    };

    double sampleRate;
    int stepsOfMove;

    HeardEqBand settings;
    float lift = 1;    ///< For mostLift(), as long as the band is at work.
    SmoothGain tuning; ///< In octaves, as one hears it.
    SmoothGain gain;   ///< In decibels.
    SmoothGain width;  ///< Q in octaves.
    SmoothGain shift;
    SmoothGain change; ///< From 0 to 1 after another type or slope was chosen.
    SmoothGain middleShare; ///< From 0 to 1: how much of the filter's change goes into the middle.
    SmoothGain sidesShare;  ///< The same for the sides.
    float beginMiddle = 1;
    float endMiddle = 1;
    float beginSides = 1;
    float endSides = 1;
    bool inMidSide = false; ///< Then the filters hold Middle and Sides instead of Left and Right.
    SmoothGain threshold;   ///< In decibels.
    float beginThreshold = 0;
    float endThreshold = 0;
    bool thresholdOnNow = false;
    bool listensNow = false;
    EqBand::Part detectorPartNow = EqBand::Part::stereo;
    Loudness loudness;
    EqCoefficients detectorFilter;
    StereoFrame detectorFirst{};
    StereoFrame detectorSecond{};
    bool detectorReady = false;
    float reaction = 1; ///< From 0 (resting at 0 dB) to 1 (at full Gain).
    float attackStep = 1;
    float releaseRest = 0;
    std::size_t countBeforeChange = 0;

    std::array<Filter, EqFilters::most> filters;
    std::size_t countNow = 0; ///< Of the filters that the sound goes through in this step.
    bool moves = false;
    bool wasCut = false; ///< So no filter is yet where it was going.
};

/// Live-only Solo for one band of an EqEffect: filters what comes into the EQ to leave only the part that the chosen
/// band touches, before its Gain, and crossfades smoothly with the normal EQ output. Costs nothing while off.
class EqSoloFilter {
public:
    using Lanes = EqBandFilter::Lanes;
    using FewLanes = EqBandFilter::FewLanes;
    static constexpr std::size_t framesInStep = EqBandFilter::framesInStep;

    explicit EqSoloFilter(double sampleRateToUse);

    void follow(const std::optional<HeardEqBand>& asked, bool atOnce);
    void arrive();
    void beginStep(const Lanes& isUsed, const Lanes& loudestBefore, std::size_t laneCount);
    void cutStep(std::size_t frames);
    bool isAtWork() const { return activeNow; }

    template <typename Frame>
    void letThrough(std::span<const Frame> dry, std::span<Frame> wet, std::size_t firstFrame);

    void turnDown(const std::array<float, trackCount>& gains);
    bool isSilent() const;
    bool isAtRest() const { return isSilent() && mix.isStill() && beginMix == endMix; }

private:
    struct Filter {
        template <typename Frame>
        void letThrough(std::span<Frame> frames, std::size_t firstFrame, bool isMoving);
        void forgetSilence(const Lanes& isUsed, const Lanes& loudestBefore, std::size_t laneCount);
        void forget();
        bool isSilent() const;

        EqCoefficients beforeChange;
        EqCoefficients begin;
        EqCoefficients end;
        Lanes first{};
        Lanes second{};
        bool isEmpty = true;
    };

    bool isStill() const;
    std::size_t filtersInUse() const;
    EqFilters design(double octaves, double octavesOfQ) const;
    void tuneThoseThatComeIn();
    void goTo(const EqFilters& wanted, float shareOfChange);

    double sampleRate;
    int stepsOfMove;
    bool isOn = false;
    bool activeNow = false;
    HeardEqBand settings;
    SmoothGain mix;
    float beginMix = 0;
    float endMix = 0;
    SmoothGain tuning;
    SmoothGain width;
    SmoothGain change;
    SmoothGain middleShare;
    SmoothGain sidesShare;
    float beginMiddle = 1;
    float endMiddle = 1;
    float beginSides = 1;
    float endSides = 1;
    std::size_t countBeforeChange = 0;
    std::array<Filter, EqFilters::most> filters;
    std::size_t countNow = 0;
    bool moves = false;
    bool wasCut = false;
};

} // namespace iconsequence
