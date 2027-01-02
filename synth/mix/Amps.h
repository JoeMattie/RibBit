#pragma once

#include "synth/mix/AmpModels.h"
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
    float sweetSpot; ///< In octaves above the place where it is at the start.
};

struct AmpRates;

/// What the sliders make of the parts of an amp.
struct AmpKnobs {
    AmpKnobs(const AmpSliders& sliders, const AmpDesign& design, const AmpRates& rates, float voicingTrimDb = 0.0f);
    AmpKnobs() = default;

    float evening = 0; ///< How far it evens out loud and quiet notes.
    float firstGain = 1;
    float firstBias = 0;
    float firstRest = 0; ///< What the first tube gives without a sound.
    float secondGain = 1;
    float bass = 0; ///< How hard this branch pushes the third tube, and the next two.
    float mid = 0;
    float treble = 0;
    float midChange = 0; ///< How much harder Mid pushes than at 50%, or softer.
    /// Each is the share of the way that a filter goes in one of the moments. They stand at the two ends of the tones
    /// around Sweet spot.
    float aboveSweetSpot = 0;
    float belowSweetSpot = 0;
    float thirdGain = 1;
    float loudness = 1;
};

/// Which amplifier, speaker box and microphone make one voicing. Changing any of the three fades cleanly.
struct AmpVoicing {
    Amp::Model model = Amp::Model::britishCrunch;
    Amp::Box box = Amp::Box::standard;
    Amp::Mic mic = Amp::Mic::nearCenter;

    friend bool operator==(const AmpVoicing&, const AmpVoicing&) = default;
};

/// Two amplifiers in one place, because one voicing goes over into another. Most of the time, only one is heard.
struct AmpPair {
    std::array<AmpVoicing, 2> voicings{};
    /// Another one for each amplifier that comes in. It holds no sound at first.
    std::array<int, 2> numbers{};
    std::array<AmpKnobs, 2> knobs; ///< One that is not heard needs none.
    float shareOfSecond = 0;       ///< From 0 to 1. The first one has the rest.
};

/// What the amps need to know about the sample rate.
struct AmpRates {
    explicit AmpRates(double sampleRate);

    /// Each is the share of the way that a filter goes in one of the moments at which the tubes work.
    struct Steps {
        float thinned;
        float firstRounded;
        float coupled;
        float secondRounded;
        float bass;
        float aboveMid;
        float belowMid;
        float treble;
    };
    struct OfModel {
        Steps steps;
        Loudspeaker::Filters speaker;
    };

    const OfModel& of(Amp::Model model) const { return models[static_cast<std::size_t>(model)]; }
    const Loudspeaker::Filters& of(Amp::Box box) const
    {
        return boxes[static_cast<std::size_t>(box) - static_cast<std::size_t>(Amp::Box::smallBox)];
    }
    const Loudspeaker::MicFilters& of(Amp::Mic mic) const
    {
        return mics[static_cast<std::size_t>(mic) - static_cast<std::size_t>(Amp::Mic::nearRim)];
    }

    std::size_t momentsInFrame; ///< So often the tubes work for each sample.
    double momentsInSecond;
    int framesOfRest; ///< So long after the last sound, nothing is left that anybody could hear.
    int framesOfHold; ///< So long a peak stands before it falls, where notes are evened out.
    float calming;    ///< The share by which a loud note counts for less with each frame, where notes are evened out.
    std::array<OfModel, Amp::modelCount> models;
    std::array<Loudspeaker::Filters, 3> boxes; ///< Small, Open and Wall.
    EqCoefficients directBlocker;
    std::array<Loudspeaker::MicFilters, 3> mics; ///< Near rim, Far center and Far rim.
};

/// A guitar amplifier for each side of four tracks. An AmpDesign makes one model or another out of it. The first tube
/// is cold biased: it cuts off one side of a wave earlier than the other. The second one squares off what comes out of
/// it. Then Bass, Mid and Treble push the third one, so that more of them also makes more dirt. At the end comes the
/// loudspeaker.
///
/// The tones of Mid are always there as they are with Mid at 50%. What Mid changes of that, it changes for the tones
/// around Sweet spot. At the start those are the same tones.
///
/// Tones far above the sample rate would come back as tones that do not belong to the note. What keeps them away is the
/// same as in Tubes.
class Amps {
public:
    static constexpr std::size_t mostFrames = HigherRate::mostFrames;
    using Knobs = AmpPair;
    using Rates = AmpRates;

    /// A few frames, each with all lanes. A sound of 1 is as loud as 0 dB. `amounts` is the share that comes out of the
    /// amps, and the rest goes past them. `loudest` rises to the loudest sample of that share. It is null when nobody
    /// wants to know.
    struct Stretch {
        std::array<Lanes, mostFrames> sounds{};
        std::array<Lanes, mostFrames> inside{}; ///< As in TracksInLanes.
        std::array<Lanes, mostFrames> amounts{};
        Lanes* loudest = nullptr;
    };

    /// Changes the sounds where they are. There is one of the knobs for each frame.
    void letThrough(Stretch& stretch, std::span<const AmpPair> knobs, const AmpRates& rates);

    /// Whether nothing would come any more without a new sound.
    bool isSilent(const AmpRates& rates) const;
    void skipSilence(std::size_t frames, const AmpRates& rates);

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
        Lanes sweetAndLower{};
        Lanes belowSweet{};
        SoftBend third;
    };

    /// One of the two amplifiers of an AmpPair.
    class Amplifier {
    public:
        explicit Amplifier(std::size_t placeInPair) : place(placeInPair) {}

        void letThrough(std::span<const Lanes> sounds, std::span<Lanes> through, std::span<const AmpPair> knobs,
            const AmpRates& rates);

        /// It is another one from now on if the pair says so.
        void follow(const AmpPair& knobs);
        void startAnew(std::size_t lane, const AmpPair& knobs, bool keepPeak = false);
        void skipSilence(std::size_t frames, const AmpRates& rates);

    private:
        void even(std::span<const Lanes> sounds, std::span<Lanes> evened, std::span<const AmpPair> knobs,
            const AmpRates& rates);
        void glow(std::span<Lanes> moments, std::span<const AmpPair> knobs, const AmpRates& rates);

        std::size_t place;
        int number = 0;
        Lanes loudest{};                    ///< Of the last notes, in both sides of a track.
        std::array<int, laneCount> held{};  ///< Frames left before loudest begins to fall.
        HigherRate higherRate;
        State state;
        Loudspeaker speaker;
        MicFilter mic;
    };

    void play(std::span<const Lanes> sounds, std::span<Lanes> through, std::span<const AmpPair> knobs,
        const AmpRates& rates);

    LaneRests rests;
    HigherRate cleanRate; ///< Matches the higher-rate latency of the dry share when blending.
    std::array<Amplifier, 2> amplifiers{Amplifier(0), Amplifier(1)};
};

} // namespace iconsequence
