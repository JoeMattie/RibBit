#pragma once

#include "synth/mix/HalfBand.h"
#include "synth/mix/HigherRate.h"
#include "synth/mix/LaneRests.h"
#include "synth/mix/Loudspeaker.h"
#include "synth/mix/SoftBend.h"

#include <array>
#include <cstddef>
#include <span>

namespace iconsequence {

/// Where the sliders of an amp stand at one moment.
struct AmpSliders {
    float gain; ///< In percent, and the next three too.
    float bass;
    float mid;
    float treble;
    float volume; ///< In decibels.
    float makeup; ///< In decibels too. It is where makeupFor() says, or on its way there.
};

/// How many decibels louder or quieter the amp has to be with this Gain, so that a sound stays as loud as it was.
float makeupFor(float gain);

/// What the sliders make of the parts of an amp.
struct AmpKnobs {
    explicit AmpKnobs(const AmpSliders& sliders);
    AmpKnobs() = default;

    float firstGain = 1;
    float firstBias = 0;
    float firstRest = 0; ///< What the first tube gives without a sound.
    float secondGain = 1;
    float bass = 0; ///< How hard this branch pushes the third tube, and the next two.
    float mid = 0;
    float treble = 0;
    float thirdGain = 1;
    float loudness = 1;
};

/// What the amps need to know about the sample rate.
struct AmpRates {
    explicit AmpRates(double sampleRate);

    /// Each is the share of the way that a filter goes in one of the moments at which the tubes work.
    struct Steps {
        float thinned;
        float rounded;
        float coupled;
        float bass;
        float aboveMid;
        float belowMid;
        float treble;
    };

    std::size_t momentsInFrame; ///< So often the tubes work for each sample.
    int framesOfRest; ///< So long after the last sound, nothing is left that anybody could hear.
    Steps steps;
    Loudspeaker::Filters speaker;
};

/// A guitar amplifier for each side of four tracks. The first tube is cold biased: it cuts off one side of a wave
/// earlier than the other. The second one squares off what comes out of it. Then Bass, Mid and Treble push the third
/// one, so that more of them also makes more dirt. At the end comes the loudspeaker.
///
/// Tones far above the sample rate would come back as tones that do not belong to the note. What keeps them away is the
/// same as in Tubes.
class Amps {
public:
    static constexpr std::size_t mostFrames = HigherRate::mostFrames;
    using Knobs = AmpKnobs;
    using Rates = AmpRates;

    /// A few frames, each with all lanes. A sound of 1 is as loud as 0 dB. `amounts` is the share that comes out of the
    /// amps, and the rest goes past them. `loudest` rises to the loudest sample of that share. It is null when nobody
    /// wants to know.
    struct Stretch {
        std::array<Lanes, mostFrames> sounds{};
        std::array<Lanes, mostFrames> amounts{};
        Lanes* loudest = nullptr;
    };

    /// Changes the sounds where they are. There is one of the knobs for each frame.
    void letThrough(Stretch& stretch, std::span<const AmpKnobs> knobs, const AmpRates& rates);

    /// Whether nothing would come any more without a new sound.
    bool isSilent(const AmpRates& rates) const;

private:
    struct Tube {
        Lanes rounded{}; ///< What goes in, without the steepest highs.
        SoftBend bend;   ///< For the same after gain and bias.
    };

    /// What the tubes and the filters around them hold.
    struct State {
        Lanes low{};
        Tube first;
        Lanes coupled{};
        Tube second;
        Lanes bass{};
        Lanes belowTreble{};
        Lanes midAndLower{};
        Lanes belowMid{};
        SoftBend third;
    };

    void glow(std::span<Lanes> moments, std::span<const AmpKnobs> knobs, const AmpRates& rates);
    void startAnew(std::size_t lane, const AmpKnobs& knobs);

    LaneRests rests;
    HigherRate higherRate;
    State state;
    Loudspeaker speaker;
};

} // namespace iconsequence
