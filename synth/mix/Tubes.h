#pragma once

#include "core/model/TubeDrive.h"
#include "synth/mix/BassSplit.h"
#include "synth/mix/HalfBand.h"
#include "synth/mix/HigherRate.h"
#include "synth/mix/LaneRests.h"
#include "synth/mix/SoftBend.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace iconsequence {

/// What Drive, Tone and Volume make of one dirt mode at one moment.
struct TubeKnobs {
    float clean = 1; ///< How much of what goes through stays as it was.
    float dirty = 0; ///< How much of it comes from the saturator.
    float firstGain = 1;
    float firstBias = 0;
    float firstRest = 0; ///< What the first stage gives without a sound.
    float secondGain = 1;
    float toneStep = 1;
    float modeAmount = 0; ///< Tape low-mid body or Transistor midrange bite, scaling with Drive.

    friend bool operator==(const TubeKnobs&, const TubeKnobs&) = default;
};

/// Two slots for click-free mode switching, plus Clean bass split parameters.
struct TubePair {
    std::array<TubeDrive::Mode, 2> modes{TubeDrive::Mode::tube, TubeDrive::Mode::tube};
    std::array<std::uint64_t, 2> numbers{0, 0}; ///< Rises whenever a slot starts anew with another mode.
    std::array<TubeKnobs, 2> knobs{};
    float shareOfSecond = 0; ///< 0 for slot 0 alone, 1 for slot 1 alone, between while crossfading.
    float cleanBass = 0;     ///< 0 when off, 1 when on.
    float gain = 1;          ///< Volume gain alone, applied to Clean bass as well.
    BassSplit::Point split{};
};

/// What the saturator needs to know about the sample rate. A step is the share of the way that a filter goes in one of
/// the moments at which the saturator works.
struct TubeRates {
    explicit TubeRates(double sampleRate);

    /// In percent, and in decibels.
    TubeKnobs knobsFor(TubeDrive::Mode mode, float drive, float tone, float volume) const;
    static float gainOf(float volumeDecibels);

    double sampleRate;
    std::size_t momentsInFrame; ///< So often the saturator works for each sample.
    double momentsInSecond;
    int framesOfRest; ///< So long after the last sound, nothing is left that anybody could hear.

    // Tube steps.
    float lowStep;
    float roundStep;
    float coupleStep;
    float directStep;
    float secondRest; ///< What the second tube gives without a sound.

    // Tape steps.
    float tapeSubStep;
    float tapeBodyStep;
    float tapeRoundStep;
    float tapeSoftStep;

    // Transistor steps.
    float transLowStep;
    float transMidHighStep;
    float transMidLowStep;
    float transRoundStep;
};

/// Saturator for each side of four tracks, with three modes (Tube, Tape, Transistor), click-free live mode switching,
/// and an optional 24 dB/oct phase-aligned Clean bass bypass.
///
/// In Tube mode with Clean bass off, this runs two cold-biased tubes (x / sqrt(1 + x * x)) at a higher rate using
/// antiderivative anti-aliasing, producing bit-identical output with zero extra cost. Tape uses smooth cubic magnetic
/// saturation with warm low-mid body and gentle high-frequency softening. Transistor uses a tighter symmetric
/// sharper-knee clipper with low thinning and midrange bite.
class Tubes {
public:
    static constexpr std::size_t mostFrames = HigherRate::mostFrames;
    using Knobs = TubePair;
    using Rates = TubeRates;

    /// A few frames, each with all lanes. A sound of 1 is as loud as 0 dB. `inside` fades from the sound as it comes in
    /// to what goes through here. Of that, `amounts` is the share that gets driven, and the rest goes past.
    struct Stretch {
        std::array<Lanes, mostFrames> sounds{};
        std::array<Lanes, mostFrames> inside{};
        std::array<Lanes, mostFrames> amounts{};
    };

    /// Changes the sounds where they are. There is one of the knobs for each frame.
    void letThrough(Stretch& stretch, std::span<const TubePair> knobs, const TubeRates& rates);

    /// Whether nothing would come any more without a new sound.
    bool isSilent(const TubeRates& rates) const;

    /// Smooth C1 cubic magnetic saturation: f(x) = x - 4/27 x^3 for |x| <= 1.5, sign(x) beyond.
    struct TapeCurve {
        static float of(float value)
        {
            constexpr float limit = 1.5f;
            constexpr float cubic = 4.0f / 27.0f;
            const float clamped = value < -limit ? -limit : (value > limit ? limit : value);
            return clamped - cubic * clamped * clamped * clamped;
        }

        static float antiderivative(float value)
        {
            constexpr float limit = 1.5f;
            constexpr float quartic = 1.0f / 27.0f;
            constexpr float tailOffset = 9.0f / 16.0f;
            const float magnitude = std::abs(value);
            const float clamped = magnitude < limit ? magnitude : limit;
            const float squared = clamped * clamped;
            const float poly = 0.5f * squared - quartic * squared * squared;
            return magnitude <= limit ? poly : magnitude - tailOffset;
        }
    };

private:
    /// Antiderivative anti-aliased saturator for piecewise polynomial curves.
    template <typename Curve>
    class CurveBend {
    public:
        void startAt(std::size_t lane, float value)
        {
            last[lane] = value;
            integral[lane] = Curve::antiderivative(value);
        }

        Lanes next(const Lanes& values)
        {
            Lanes result;
            for (std::size_t lane = 0; lane < laneCount; ++lane) {
                const float value = values[lane];
                const float nextIntegral = Curve::antiderivative(value);
                const float delta = value - last[lane];
                const bool hasStep = std::abs(delta) > 1e-4f;
                const float safeDelta = hasStep ? delta : 1.0f;
                const float average = hasStep
                    ? (nextIntegral - integral[lane]) / safeDelta
                    : Curve::of(0.5f * (last[lane] + value));
                last[lane] = value;
                integral[lane] = nextIntegral;
                result[lane] = average;
            }
            return result;
        }

    private:
        Lanes last{};
        Lanes integral{};
    };

    /// Symmetric C1 sharper-knee diode/transistor clipper: linear to 0.75, quadratic bend to 1.25, clamped beyond.
    struct TransistorCurve {
        static float of(float value)
        {
            constexpr float kneeStart = 0.75f;
            constexpr float kneeEnd = 1.25f;
            constexpr float twiceWidth = 2.0f * (kneeEnd - kneeStart);
            const float magnitude = std::abs(value);
            const float sign = value < 0.0f ? -1.0f : 1.0f;
            const float rest = magnitude < kneeEnd ? kneeEnd - magnitude : 0.0f;
            const float bent = sign * (1.0f - rest * rest / twiceWidth);
            return magnitude <= kneeStart ? value : (magnitude >= kneeEnd ? sign : bent);
        }

        static float antiderivative(float value)
        {
            constexpr float kneeStart = 0.75f;
            constexpr float kneeEnd = 1.25f;
            constexpr float width = kneeEnd - kneeStart;
            constexpr float startArea = 0.5f * kneeStart * kneeStart;
            constexpr float bendOffset = width * width / 6.0f;
            constexpr float tailOffset = kneeStart - startArea + bendOffset;
            const float magnitude = std::abs(value);
            const float rest = magnitude < kneeEnd ? kneeEnd - magnitude : 0.0f;
            const float low = 0.5f * magnitude * magnitude;
            const float mid = startArea + (magnitude - kneeStart) - bendOffset + (rest * rest * rest) / (6.0f * width);
            const float high = magnitude - tailOffset;
            return magnitude <= kneeStart ? low : (magnitude >= kneeEnd ? high : mid);
        }
    };

    struct Tube {
        Lanes rounded{}; ///< What goes in, without the steepest highs.
        SoftBend bend;   ///< For the same after gain and bias.
    };

    /// What the filters and saturators of one mode slot hold.
    struct State {
        Lanes low{};
        Tube first;
        Lanes coupled{};
        Tube second;
        Lanes bright{};
        Lanes direct{};
        CurveBend<TapeCurve> tape;
        CurveBend<TransistorCurve> transistor;
    };

    struct Slot {
        std::size_t place = 0;
        std::uint64_t number = 0;
        std::optional<TubeKnobs> warmFor; ///< Empty when a lane has started anew.
        State state;

        void follow(const TubePair& pair);
        void forget(std::size_t lane);
    };

    struct Divided {
        std::array<Lanes, mostFrames> driven;
        std::array<Lanes, mostFrames> bass;
    };

    void divide(std::span<const Lanes> sounds, std::span<const TubePair> knobs, Divided& divided);
    void play(std::span<Lanes> moments, std::span<const Lanes> amounts, std::span<const TubePair> knobs,
        const TubeRates& rates);
    static void glowSlot(Slot& slot, TubeDrive::Mode mode, std::span<Lanes> moments, std::span<const Lanes> amounts,
        std::span<const TubePair> knobs, const TubeRates& rates);
    static void glowTube(Slot& slot, std::span<Lanes> moments, std::span<const Lanes> amounts,
        std::span<const TubePair> knobs, const TubeRates& rates);
    static void glowTape(Slot& slot, std::span<Lanes> moments, std::span<const Lanes> amounts,
        std::span<const TubePair> knobs, const TubeRates& rates);
    static void glowTransistor(Slot& slot, std::span<Lanes> moments, std::span<const Lanes> amounts,
        std::span<const TubePair> knobs, const TubeRates& rates);
    void forget(std::size_t lane);
    static void warmUpTube(State& state, TubeKnobs knobs);
    static void warmUpTape(State& state, TubeKnobs knobs);
    static void warmUpTransistor(State& state, TubeKnobs knobs);

    LaneRests rests;
    HigherRate higherRate;
    HigherRate bassRate;
    BassSplit split;
    bool bassWasOn = false;
    std::array<Slot, 2> slots{Slot{.place = 0}, Slot{.place = 1}};
};

} // namespace iconsequence
