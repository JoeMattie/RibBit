#pragma once

#include "synth/mix/HalfBand.h"
#include "synth/mix/HigherRate.h"
#include "synth/mix/LaneRests.h"
#include "synth/mix/SoftBend.h"

#include <array>
#include <cstddef>
#include <span>

namespace iconsequence {

/// State-variable biquad coefficients for the post-distortion tone stack.
struct ToneCoeffs {
    float a1 = 0;
    float a2 = 0;
    float a3 = 0;
    float m0 = 1;
    float m1 = 0;
    float m2 = 0;

    friend bool operator==(const ToneCoeffs&, const ToneCoeffs&) = default;
};

/// What the distortion sliders produce at one frame.
struct DistortionKnobs {
    float gain = 0;        ///< From 0 to 1.
    float dirtBlend = 0;   ///< Smooth crossfade from clean unity at 0% to full distortion core.
    float firstGain = 1;
    float firstBias = 0;
    float firstRest = 0;
    float secondGain = 1;
    float makeup = 1;
    float outGain = 1;
    bool hasBass = false;
    bool hasTreble = false;
    bool hasScoop = false;
    ToneCoeffs bass;
    ToneCoeffs treble;
    ToneCoeffs scoop;

    friend bool operator==(const DistortionKnobs&, const DistortionKnobs&) = default;
};

/// Sample-rate-dependent constants for Distortions.
struct DistortionRates {
    explicit DistortionRates(double sampleRateToUse);

    /// `gain`, `bass`, `treble`, `scoop` in percent; `sweetSpotOctaves` above 525 Hz; `volumeDb` in decibels.
    DistortionKnobs knobsFor(
        float gain, float bass, float treble, float scoop, float sweetSpotOctaves, float volumeDb) const;

    double sampleRate;
    std::size_t momentsInFrame;
    double momentsInSecond;
    int framesOfRest;
    float tightStep;
    float preStep;
    float coupleStep;
    float midStep;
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

/// Hard-edge rock and metal distortion for four stereo tracks at once (eight SIMD lanes).
///
/// Stage 1 applies a light asymmetric soft bend; Stage 2 applies a branchless ADAA1 hard-edge clipper inside
/// HigherRate oversampling. Bass, Treble, Scoop at Sweet spot and presence/fizz shaping follow at base rate. At Gain
/// 0% the distortion core and presence/fizz shaping bypass smoothly to clean unity.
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
    };

    void runCore(std::span<Lanes> moments, std::span<const DistortionKnobs> knobs, const DistortionRates& rates);
    void runToneStack(std::span<Lanes> sound, std::span<const DistortionKnobs> knobs, const DistortionRates& rates);
    void forget(std::size_t lane, const DistortionKnobs& knobs);

    LaneRests rests;
    HigherRate higherRate;
    std::array<Lanes, HigherRate::framesLate> dryDelay{};
    std::size_t dryIndex = 0;
    CoreState core;
    SvfState bassFilter;
    SvfState trebleFilter;
    SvfState scoopFilter;
    SvfState presenceFilter;
    SvfState fizzFilter;
};

} // namespace iconsequence
