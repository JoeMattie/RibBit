#pragma once

#include "synth/mix/Distortions.h"
#include "synth/mix/HeardEffects.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/TrackBuffers.h"
#include "synth/mix/TracksInLanes.h"

#include <array>

namespace iconsequence {

/// The sound of a Distortion pedal. Each track goes through by itself, and what goes through is no longer heard without
/// it. What comes out is about three samples late, less than 0.1 ms, and the part of a track that goes past waits as
/// long. Safe on the sound thread.
class DistortionEffect {
public:
    using Amounts = TracksInLanes<Distortions>::Amounts;

    explicit DistortionEffect(double sampleRateToUse);
    DistortionEffect(double sampleRateToUse, float levelOfZero, bool fadesIn = false);

    void follow(const HeardDistortion& distortion, const Amounts& amounts);
    void leave();
    void arrive();
    void letThrough(const TrackBlocks& tracks);
    void turnDown(const std::array<float, trackCount>& gains);
    void reset();
    bool isAnyUsed() const;
    bool isSilent() const;

private:
    bool isStill() const;
    DistortionKnobs knobsNow() const;

    double sampleRate;
    float initialZeroDecibels;
    TracksInLanes<Distortions> way;
    HeardDistortion settings = asHeard(Distortion{});

    SmoothGain gain;
    SmoothGain bass;
    SmoothGain treble;
    SmoothGain scoop;
    SmoothGain sweetSpot; ///< In octaves above 525 Hz.
    SmoothGain volume;    ///< In decibels.
    DistortionKnobs settled;
};

} // namespace iconsequence
