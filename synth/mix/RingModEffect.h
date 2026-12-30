#pragma once

#include "core/playback/PlaceInPattern.h"
#include "synth/mix/HeardEffects.h"
#include "synth/mix/RingMods.h"
#include "synth/mix/RoundsInSong.h"
#include "synth/mix/Sidechains.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/TrackBuffers.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace iconsequence {

/// Musical ring modulator and single-sideband frequency shifter. Each track goes through by itself, with zero latency.
/// Safe on the sound thread.
class RingModEffect {
public:
    using Amounts = std::array<HeardValue, trackCount>;

    explicit RingModEffect(double sampleRateToUse);
    RingModEffect(double sampleRateToUse, bool fadesIn);

    void follow(const HeardRingMod& ringMod, const Amounts& amounts, double stepFramesNow = 1);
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

private:
    static constexpr std::size_t tracksInRow = laneCount / 2;
    static constexpr std::size_t rowCountLocal = trackCount / tracksInRow;

    struct PendingPitch {
        int framesUntil = 0;
        float octaves = 0;
    };

    struct PitchLane {
        static constexpr std::size_t maxPending = 16;

        std::array<PendingPitch, maxPending> pending{};
        std::size_t pendingCount = 0;
        float octaves = 0; ///< Relative to 220 Hz (0.0 = 220 Hz).

        void reset();
        void enqueue(int framesLate, float octavesAboveRef);
        void step();
        bool isAtRest() const { return pendingCount == 0 && octaves == 0.0f; }
    };

    void moveTo(const Amounts& amounts);
    bool isTrackUsed(std::size_t track) const;
    bool hasSound(const TrackBlocks& tracks, int frame) const;
    double wobbleRoundSeconds() const;
    float nextWobble(const std::optional<PlaceInPattern>& place, int frame, bool isHeard);
    void restAll();

    double sampleRate;
    int moveFrames;
    int framesUntilRest;
    float mostWobbleOctPerFrame;
    double stepFrames = 1;
    bool isNew = true;
    bool isIn = false;

    HeardRingMod settings = asHeard(RingMod{});
    std::array<SmoothGain, trackCount> amountOf{};

    SmoothGain frequencyOct; ///< Fixed carrier octaves relative to 220 Hz.
    SmoothGain transposeOct; ///< Follow-notes offset in octaves (-2 to +2).
    SmoothGain wave;         ///< From 0 to 1.
    SmoothGain wobble;       ///< In octaves (0 to 2).
    SmoothGain mix;          ///< From 0 to 1.
    SmoothGain wBoth;        ///< Direction weights summing to 1.
    SmoothGain wUp;
    SmoothGain wDown;
    SmoothGain followBlend;  ///< 0 for fixed frequency, 1 for Follow notes.

    RoundsInSong rounds;
    RoundsInSong::Length roundLength{};
    double freeWobblePhase = 0;
    float wobbleOct = 0;
    bool wobbleJumps = true;
    int quietFrames = 0;

    std::array<double, trackCount> carrierPhase{};
    std::array<PitchLane, trackCount> pitchLanes{};

    RingModRates rates;
    std::array<RingModRow, rowCountLocal> rows{};
};

} // namespace iconsequence
