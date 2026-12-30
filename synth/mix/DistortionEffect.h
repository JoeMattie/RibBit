#pragma once

#include "core/playback/PlaceInPattern.h"
#include "synth/mix/Distortions.h"
#include "synth/mix/HeardEffects.h"
#include "synth/mix/RoundsInSong.h"
#include "synth/mix/Sidechains.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/TrackBuffers.h"
#include "synth/mix/TracksInLanes.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace iconsequence {

/// The sound of a Distortion pedal. Each track goes through by itself, and what goes through is no longer heard without
/// it. What comes out is about three samples late, less than 0.1 ms, and the part of a track that goes past waits as
/// long. Safe on the sound thread.
class DistortionEffect {
public:
    using Amounts = TracksInLanes<Distortions>::Amounts;

    explicit DistortionEffect(double sampleRateToUse);
    DistortionEffect(double sampleRateToUse, float levelOfZero, bool fadesIn = false);

    void follow(const HeardDistortion& distortion, const Amounts& amounts, double stepFramesNow = 1);
    void leave();
    void arrive();
    void startAfresh();
    void letThrough(const TrackBlocks& tracks,
        const std::optional<PlaceInPattern>& place = std::nullopt,
        const Sidechains& sidechains = {});
    void turnDown(const std::array<float, trackCount>& gains);
    void reset();
    bool isAnyUsed() const;
    bool goesByPlace() const;
    bool isSilent() const;
    bool isAtRest() const;
    std::uint32_t bumperHits(std::size_t track = 0) const;
    std::uint32_t totalBumperHits() const;

private:
    struct PendingShot {
        int framesUntil = 0;
        float strength = 0;
    };

    struct PinballLane {
        static constexpr std::size_t maxPending = 32;

        PinballTrajectory trajectory;
        std::array<PendingShot, maxPending> pending{};
        std::size_t pendingCount = 0;

        void reset();
        void enqueue(int framesLate, float strength);
        float step(double dt, float maxOctaves, double roundSeconds);
        bool isAtRest() const { return pendingCount == 0 && trajectory.isAtRest(); }
    };

    bool isStill() const;
    double roundSeconds() const;
    void updateSettled();
    float nextRoll(const std::optional<PlaceInPattern>& place, int frame, bool isHeard, float rollOctMax);
    bool hasSound(const TrackBlocks& tracks, int frame) const;

    double sampleRate;
    float initialZeroDecibels;
    int framesUntilRest;
    float mostRollOctPerFrame;
    double stepFrames = 1;
    TracksInLanes<Distortions> way;
    HeardDistortion settings = asHeard(Distortion{});

    SmoothGain gain;
    SmoothGain bass;
    SmoothGain treble;
    SmoothGain scoop;
    SmoothGain sweetSpot; ///< In octaves above 525 Hz.
    SmoothGain volume;    ///< In decibels.
    SmoothGain magic;     ///< In percent.
    SmoothGain ballBlend; ///< 0 for Roll, 1 for Shoot.

    RoundsInSong rounds;
    RoundsInSong::Length roundLength;
    double freePhase = 0;
    float rollOct = 0;
    bool rollJumps = true;
    int quietFrames = 0;
    std::array<PinballLane, trackCount> balls{};

    double sweetSpotHz = 525.0;
    float settledApCoeff = 0;
    DistortionKnobs settled;
};

} // namespace iconsequence
