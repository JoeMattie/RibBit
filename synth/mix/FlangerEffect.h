#pragma once

#include "core/playback/PlaceInPattern.h"
#include "synth/mix/HeardEffects.h"
#include "synth/mix/RoundsInSong.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/TrackBuffers.h"

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

namespace iconsequence {

/// The sound of an Astro-Matic (Flanger) pedal. Each track goes through by itself with cubic fractional delay, bipolar
/// bounded feedback (DC blocker + Nyquist damping + soft algebraic ceiling), stereo LFO phase spread, and optional
/// dual-line through-zero cancellation. Safe on the sound thread apart from construction.
class FlangerEffect {
public:
    using Amounts = std::array<HeardValue, trackCount>;

    /// Fixed reference delay (3 ms, rounded to whole frames) used by Through-zero dual-tape mode so the modulated line
    /// sweeps cleanly across 0 ms relative delay.
    static int throughZeroDelayFrames(double sampleRate);

    explicit FlangerEffect(double sampleRateToUse);
    FlangerEffect(double sampleRateToUse, float levelOfZero, bool singleTrack = false, bool fadesIn = false);

    void follow(const HeardFlanger& flanger, const Amounts& amounts, double stepFramesNow = 1);
    void leave();
    void arrive();
    void startAfresh();
    void letThrough(const TrackBlocks& tracks, const std::optional<PlaceInPattern>& place = std::nullopt);
    void turnDown(const std::array<float, trackCount>& gains);
    /// Resets all buffers and state in place without allocating or freeing memory.
    void reset();
    /// Copies state and delay buffers from another instance of identical shape without allocating.
    void copyStateFrom(const FlangerEffect& other);

    bool isAnyUsed() const;
    bool goesByPlace() const;
    bool isSilent() const;
    bool isAtRest() const;
    float sweep() const { return lfoL * depth.now(); }

private:
    static constexpr int mostAtOnce = 32;

    struct Lane {
        std::array<float, 2> dcX{};
        std::array<float, 2> dcY{};
        std::array<float, 2> lp{};
        std::size_t wetWrite = 0;
        std::size_t dryWrite = 0;
        int quietFrames = 0;

        bool isSilent(int limit) const { return quietFrames >= limit; }
    };

    bool isTrackUsed(std::size_t track) const;
    void moveTo(const Amounts& amounts);
    void clearLane(std::size_t track);
    bool hasTrackSound(const TrackBlocks& tracks, int frame) const;
    void stepLfo(const std::optional<PlaceInPattern>& place, int frame, bool isHeard, float stereoNow);
    float classicDelaySamples(float baseMs, float depthShare, float lfo) const;
    float tzDelaySamples(float baseMs, float depthShare, float lfo) const;
    void letThroughChunk(const TrackBlocks& tracks, const std::optional<PlaceInPattern>& place, int start, int frames);

    double sampleRate;
    float initialZeroDecibels;
    std::size_t laneCount;
    int moveFrames;
    int framesUntilRest;
    float mostLfoPerFrame;
    int refFrames;
    float refMs;
    std::size_t wetSize;
    std::size_t wetMask;
    std::size_t drySize;
    std::size_t dryMask;
    float maxDelaySamples;
    int framesUntilSilent;
    float dcR;
    float dcNorm;
    float lpAlpha;

    bool isNew = true;
    bool isIn = false;
    double stepFrames = 1;
    HeardFlanger settings = asHeard(Flanger{});

    std::array<float, trackCount> full{};
    std::array<SmoothGain, trackCount> inside;
    std::array<SmoothGain, trackCount> amountOf;

    SmoothGain depth;    ///< 0 to 1.
    SmoothGain delayLog; ///< log2(delayMs / 1.5).
    SmoothGain feedback; ///< -0.95 to +0.95.
    SmoothGain stereo;   ///< 0 to 1.
    SmoothGain mix;      ///< 0 to 1.
    SmoothGain tzBlend;  ///< 0 for Classic, 1 for Through zero.

    RoundsInSong rounds;
    RoundsInSong::Length roundLength;
    double freePhase = 0;
    float lfoL = 0;
    float lfoR = 0;
    bool lfoJumps = true;
    int restQuietFrames = 0;

    std::array<Lane, trackCount> lanes{};
    std::vector<float> wetBuffers; ///< laneCount * 2 * wetSize.
    std::vector<float> dryBuffers; ///< laneCount * 2 * drySize.
};

} // namespace iconsequence
