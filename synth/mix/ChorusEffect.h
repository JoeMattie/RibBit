#pragma once

#include "core/playback/PlaceInPattern.h"
#include "synth/mix/BassSplit.h"
#include "synth/mix/HeardEffects.h"
#include "synth/mix/RoundsInSong.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/TrackBuffers.h"

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

namespace iconsequence {

/// Multi-voice stereo chorus and pitch vibrato. Each track gets its own modulated stereo delay lines, with an optional
/// 24 dB/oct phase-aligned clean-bass split that keeps sub-bass mono and unmodulated, and an optional warm analog-style
/// low-pass rolloff on the wet voices only. Safe on the sound thread after construction.
class ChorusEffect {
public:
    using Amounts = std::array<HeardValue, trackCount>;

    static constexpr std::size_t maxVoices = static_cast<std::size_t>(ChorusVoices::highest);

    explicit ChorusEffect(double sampleRateToUse);
    ChorusEffect(double sampleRateToUse, float levelOfZero, std::size_t maxTracks = trackCount, bool fadesIn = false);

    /// Counts for what comes next. Moves smoothly without clicks; a new ChorusEffect starts there unless `fadesIn`.
    void follow(const HeardChorus& chorus, const Amounts& amounts, double stepFramesNow = 1);

    /// All tracks go past it from now on, smoothly without a click.
    void leave();

    /// Jumps all smoothers immediately to their target values.
    void arrive();

    /// Resets LFO phases and silence tracking for a fresh song start.
    void startAfresh();

    /// Processes all active tracks in place. `place` is that of the first frame while playing, or empty while stopped.
    void letThrough(const TrackBlocks& tracks, const std::optional<PlaceInPattern>& place = std::nullopt);

    /// Scales held delay and filter state for a song handover.
    void turnDown(const std::array<float, trackCount>& gains);

    /// Clears all audio buffers and resets state in place with zero heap allocation.
    void reset();

    /// Copies full DSP state into this pre-allocated instance without allocating on the sound thread.
    void copyStateFrom(const ChorusEffect& other);

    bool isAnyUsed() const;
    bool goesByPlace() const;
    bool isSilent() const;
    bool isAtRest() const;

    std::size_t ringCapacity() const { return ringSize; }
    std::size_t trackLimit() const { return trackCapacity; }

private:
    struct WarmState {
        float bandL{};
        float lowL{};
        float bandR{};
        float lowR{};

        void clear() { *this = {}; }
        void scale(float gain)
        {
            bandL *= gain;
            lowL *= gain;
            bandR *= gain;
            lowR *= gain;
        }
        float energy() const
        {
            return std::abs(bandL) + std::abs(lowL) + std::abs(bandR) + std::abs(lowR);
        }
    };

    struct FrameKnobs {
        std::array<float, maxVoices> delayL{};
        std::array<float, maxVoices> delayR{};
        std::array<float, maxVoices> gainL{};
        std::array<float, maxVoices> gainR{};
        std::size_t activeVoices = 0;
        float dryGain = 1.0f;
        float wetGain = 0.0f;
        float warmBlend = 0.0f;
        float cleanBass = 0.0f;
        BassSplit::Point split{};
    };

    static constexpr std::size_t chunkFrames = 32;

    void set(const HeardChorus& wanted);
    void moveAmounts(const Amounts& amounts);
    void clearTrack(std::size_t track);
    void clearAllTracks();
    bool isTrackUsed(std::size_t track) const;
    bool hasInputSound(const TrackBlocks& tracks, int frame) const;
    FrameKnobs nextFrameKnobs(const std::optional<PlaceInPattern>& place, int frame, bool isHeard);
    void processChunk(const TrackBlocks& tracks,
        int startFrame,
        std::size_t count,
        const std::array<FrameKnobs, chunkFrames>& knobs);

    double sampleRate;
    float zeroDecibels;
    float invZeroDecibels;
    std::size_t trackCapacity;
    std::size_t ringSize;
    std::size_t ringMask;
    int moveFrames;
    int framesUntilTailQuiet;
    int framesUntilRest;
    float maxSweepFrames;
    float minDelayFrames;
    float maxDelayFrames;
    std::array<float, maxVoices> baseDelayFrames{};

    // 2-pole Butterworth SVF coefficients for Warm wet low-pass rolloff (~4.8 kHz).
    float warmA1 = 0.0f;
    float warmA2 = 0.0f;
    float warmA3 = 0.0f;

    bool isNew = true;
    bool isIn = false;
    double stepFrames = 1.0;
    HeardChorus settings = asHeard(Chorus{});

    std::array<SmoothGain, trackCount> amountOf{};
    std::array<SmoothGain, trackCount> wetIn{};
    SmoothGain depth{};
    SmoothGain stereo{};
    SmoothGain mix{};
    SmoothGain warmBlend{};
    SmoothGain cleanBass{};
    SmoothGain splitOctaves{};
    std::array<SmoothGain, maxVoices> voiceGain{};
    std::array<SmoothGain, maxVoices> voicePhase{};
    std::array<SmoothGain, maxVoices> voicePan{};

    RoundsInSong rounds{};
    RoundsInSong::Length roundLength{};
    double freePhase = 0.0;
    int quietFrames = 0;

    std::vector<float> delayLeft;
    std::vector<float> delayRight;
    std::vector<std::size_t> writePos;
    std::vector<int> tailQuietFrames;
    std::vector<WarmState> warmState;
    std::vector<BassSplit> bassSplits;
};

} // namespace iconsequence
