#pragma once

#include "synth/mix/HalfBand.h"
#include "synth/mix/HigherRate.h"
#include "synth/mix/LaneRests.h"
#include "synth/mix/SoftBend.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>

namespace iconsequence {

/// What Drive, Tone and Volume make of the tubes at one moment.
struct TubeKnobs {
    float clean = 1; ///< How much of what goes through stays as it was.
    float dirty = 0; ///< How much of it comes from the tubes.
    float firstGain = 1;
    float firstBias = 0;
    float firstRest = 0; ///< What the first tube gives without a sound.
    float secondGain = 1;
    float toneStep = 1;

    friend bool operator==(const TubeKnobs&, const TubeKnobs&) = default;
};

/// What the tubes need to know about the sample rate. A step is the share of the way that a filter goes in one of the
/// moments at which the tubes work.
struct TubeRates {
    explicit TubeRates(double sampleRate);

    /// In percent, and in decibels.
    TubeKnobs knobsFor(float drive, float tone, float volume) const;

    std::size_t momentsInFrame; ///< So often the tubes work for each sample.
    double momentsInSecond;
    int framesOfRest; ///< So long after the last sound, nothing is left that anybody could hear.
    float lowStep;
    float roundStep;
    float coupleStep;
    float directStep;
    float secondRest; ///< What the second tube gives without a sound.
};

/// Two tubes for each side of four tracks. The first one is cold biased: it cuts off one side of a wave earlier than
/// the other, which adds the second harmonic. The second one squares off what comes out of the first.
///
/// A tube bends each value to x / sqrt(1 + x * x). That makes tones far above the sample rate, which would come back as
/// tones that do not belong to the note. Three things keep them away. The tubes work at a higher rate. Each one gives
/// the average over the way from one moment to the next. And the highs are rounded off before it, so that no step is
/// steep.
class Tubes {
public:
    static constexpr std::size_t mostFrames = HigherRate::mostFrames;
    using Knobs = TubeKnobs;
    using Rates = TubeRates;

    /// A few frames, each with all lanes. A sound of 1 is as loud as 0 dB. `inside` fades from the sound as it comes in
    /// to what goes through here. Of that, `amounts` is the share that the tubes get, and the rest goes past them.
    struct Stretch {
        std::array<Lanes, mostFrames> sounds{};
        std::array<Lanes, mostFrames> inside{};
        std::array<Lanes, mostFrames> amounts{};
    };

    /// Changes the sounds where they are. There is one of the knobs for each frame.
    void letThrough(Stretch& stretch, std::span<const TubeKnobs> knobs, const TubeRates& rates);

    /// Whether nothing would come any more without a new sound.
    bool isSilent(const TubeRates& rates) const;

private:
    struct Tube {
        Lanes rounded{}; ///< What goes in, without the steepest highs.
        SoftBend bend;   ///< For the same after gain and bias.
    };

    /// What the filters between the tubes and in front of them hold.
    struct State {
        Lanes low{};
        Tube first;
        Lanes coupled{};
        Tube second;
        Lanes bright{};
        Lanes direct{};
    };

    void glow(std::span<Lanes> moments, std::span<const Lanes> amounts, std::span<const TubeKnobs> knobs,
        const TubeRates& rates);
    void forget(std::size_t lane);
    static void warmUp(State& state, TubeKnobs knobs);

    LaneRests rests;
    HigherRate higherRate;
    std::optional<TubeKnobs> warmFor; ///< Empty when a lane has started anew.
    State state;
};

} // namespace iconsequence
