#pragma once

#include "core/model/Pattern.h"
#include "synth/mix/HalfBand.h"
#include "synth/mix/HigherRate.h"
#include "synth/mix/LaneRests.h"
#include "synth/mix/SoftBend.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace iconsequence {

/// State-variable biquad coefficients for the post-loop tone stack.
struct ToneCoeffs {
    float a1 = 0;
    float a2 = 0;
    float a3 = 0;
    float m0 = 1;
    float m1 = 0;
    float m2 = 0;

    friend bool operator==(const ToneCoeffs&, const ToneCoeffs&) = default;
};

/// Deterministic pinball trajectory for Shoot mode (zero randomness).
/// On a note start, shoots upward from the current position proportionally to note loudness, bounces between top and
/// bottom bumpers faster and faster with shrinking arcs, and comes to rest at Sweet spot (0 octaves).
struct PinballTrajectory {
    static constexpr float ampDecay = 0.77f;
    static constexpr float timeDecay = 0.80f;
    static constexpr float restOctaves = 0.015f;
    static constexpr int maxBounces = 22;

    bool active = false;
    int bounceIndex = 0;
    float yStart = 0;
    float yTarget = 0;
    float peakAmp = 0;
    double phase = 0;
    double arcSeconds = 0.12;
    float yNow = 0;
    std::uint32_t bumperHits = 0;

    void reset();
    void shoot(float strength, float maxOctaves, double roundSeconds);
    float step(double dt, double roundSeconds);
    bool isAtRest() const { return !active && yNow == 0; }
};

/// What the distortion and phaser sliders produce at one frame.
struct DistortionKnobs {
    float gain = 0;        ///< From 0 to 1.
    float dirtBlend = 0;   ///< Smooth crossfade from clean unity at 0% to full distortion core.
    float firstGain = 1;
    float firstBias = 0;
    float firstRest = 0;
    float secondGain = 1;
    float makeup = 1;
    float smallSigGain = 1;
    float magic = 0;       ///< From 0 to 1.
    float wetMix = 0;      ///< Up to 0.5 for full notch cancellation.
    float kMagic = 0;      ///< Strictly <= 0.78 < 1 for unconditional stability.
    float phaserNorm = 1;
    float outGain = 1;
    bool hasBass = false;
    bool hasTreble = false;
    bool hasScoop = false;
    ToneCoeffs bass;
    ToneCoeffs treble;
    ToneCoeffs scoop;
    /// Per-track TPT 1st-order all-pass coefficient g / (1 + g) at the oversampled rate.
    std::array<float, trackCount> apCoeff{};

    friend bool operator==(const DistortionKnobs&, const DistortionKnobs&) = default;
};

/// Sample-rate-dependent constants for Distortions.
struct DistortionRates {
    explicit DistortionRates(double sampleRateToUse);

    /// `gain`, `bass`, `treble`, `scoop`, `magic` in percent; `sweetSpotOctaves` above 525 Hz; `volumeDb` in decibels.
    DistortionKnobs knobsFor(float gain,
        float bass,
        float treble,
        float scoop,
        float sweetSpotOctaves,
        float volumeDb,
        float magic,
        const std::array<float, trackCount>& notchOctaves) const;

    float allPassCoeff(double sweetSpotHz, float octavesOffset) const;

    double sampleRate;
    std::size_t momentsInFrame;
    double momentsInSecond;
    int framesOfRest;
    float tightStep;
    float preStep;
    float coupleStep;
    float midStep;
    float dcFbStep;
    float envAtkStep;
    float envRelStep;
    ToneCoeffs presence;
    ToneCoeffs fizz;
};

/// Branchless ADAA1 asymmetric hard-edge clipper: f(x) = clamp(x, -negLim, posLim).
class HardEdge {
public:
    static constexpr float posLim = 1.0f;
    static constexpr float negLim = 0.82f;

    void forget(std::size_t lane)
    {
        lastX[lane] = 0;
        lastF[lane] = 0;
    }

    void reset()
    {
        lastX.fill(0);
        lastF.fill(0);
    }

    float next(std::size_t lane, float x);

private:
    static float antideriv(float x);
    static float eval(float x);

    Lanes lastX{};
    Lanes lastF{};
};

/// Hard-edge rock and metal distortion inside a 6-stage (4 pre + 2 post) split TPT all-pass phaser feedback loop,
/// for four stereo tracks at once (eight SIMD lanes).
///
/// The split phaser runs inside HigherRate oversampling (zero bulk delay in the loop). A 22 Hz DC blocker, strict
/// algebraic feedback ceiling, passive dry-input envelope small-signal gain normalizer (small-signal loop gain
/// strictly <= 0.78 < 1 at silence), and post-loop SVF tone stack keep the loop unconditionally bounded across 44.1
/// to 192 kHz and all control extremes. At Gain 0% the distortion core is unity, yielding a clean 6-stage phaser.
class Distortions {
public:
    static constexpr std::size_t mostFrames = HigherRate::mostFrames;
    using Knobs = DistortionKnobs;
    using Rates = DistortionRates;

    struct Stretch {
        std::array<Lanes, mostFrames> sounds{};
        std::array<Lanes, mostFrames> inside{};
        std::array<Lanes, mostFrames> amounts{};
    };

    void setRow(std::size_t row) { firstTrack = row * (laneCount / 2); }
    void letThrough(Stretch& stretch, std::span<const DistortionKnobs> knobs, const DistortionRates& rates);
    void reset();
    bool isSilent(const DistortionRates& rates) const;

private:
    struct SvfState {
        Lanes ic1{};
        Lanes ic2{};

        void forget(std::size_t lane)
        {
            ic1[lane] = 0;
            ic2[lane] = 0;
        }
        void reset()
        {
            ic1.fill(0);
            ic2.fill(0);
        }
    };

    struct CoreState {
        Lanes low{};
        Lanes pre{};
        Lanes couple{};
        Lanes mid{};
        SoftBend stage1;
        HardEdge stage2;
        std::array<Lanes, 4> apPre{};
        std::array<Lanes, 2> apPost{};
        Lanes fbDc{};
        Lanes fbLast{};
    };

    template <bool UsePhaser, bool UseDirt>
    void runCore(std::span<Lanes> moments,
        std::span<const DistortionKnobs> knobs,
        std::span<const Lanes> kEffPerFrame,
        const DistortionRates& rates);
    void runToneStack(std::span<Lanes> sound, std::span<const DistortionKnobs> knobs, const DistortionRates& rates);
    void forget(std::size_t lane, const DistortionKnobs& knobs);
    Lanes tailPeak() const;

    std::size_t firstTrack = 0;
    LaneRests rests;
    HigherRate higherRate;
    std::array<Lanes, HigherRate::framesLate> dryDelay{};
    std::size_t dryIndex = 0;
    Lanes envX{};
    CoreState core;
    SvfState bassFilter;
    SvfState trebleFilter;
    SvfState scoopFilter;
    SvfState presenceFilter;
    SvfState fizzFilter;
};

} // namespace iconsequence
