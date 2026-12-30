#pragma once

#include "core/model/Values.h"
#include "core/support/Bounded.h"

namespace iconsequence {

/// In percent.
using AmpGain = Bounded<struct AmpGainTag, 0, 100>;
using AmpBass = Bounded<struct AmpBassTag, 0, 100>;
using AmpMid = Bounded<struct AmpMidTag, 0, 100>;
using AmpTreble = Bounded<struct AmpTrebleTag, 0, 100>;

/// In hertz.
using AmpSweetSpot = Bounded<struct AmpSweetSpotTag, 150, 4000>;

/// In halves of a decibel.
using AmpVolume = Bounded<struct AmpVolumeTag, -24, 48>;

/// Makes whole tracks sound as if they came out of a guitar amplifier with its loudspeaker. Each track goes through by
/// itself.
struct Amp {
    /// Which amplifier it is. Each breaks up in its own way and has a loudspeaker of its own.
    enum class Model {
        britishCrunch,
        acoustic,
        metal,
        bass,
        tinyRadio,
        americanClean,
        americanTweed,
        britishChime
    };
    static constexpr int modelCount = 8;

    /// Which speaker cabinet shapes what comes out of the tubes. `standard` is the cabinet of the chosen Model.
    enum class Box {
        standard,
        smallBox,
        open,
        wall,
        direct
    };
    static constexpr int boxCount = 5;

    /// Where the virtual microphone sits in front of the speaker. Pure tone shaping with zero added delay.
    enum class Mic {
        nearCenter,
        nearRim,
        farCenter,
        farRim
    };
    static constexpr int micCount = 4;

    AmpGain gain{50}; ///< From clean to a lot of dirt. The acoustic one stays clean and evens out loud and quiet notes.
    AmpBass bass{50}; ///< This one and the next two act on each other, and none of them leaves a sound as it was.
    AmpMid mid{50};
    AmpTreble treble{50};
    /// At 0, most sounds stay about as loud as they were, whatever Gain says. The loudspeaker holds back the highest
    /// tones, so a hi-hat gets quieter.
    AmpVolume volume{0};
    /// The middle of the tones that Mid makes louder or quieter. With Mid at 50%, it changes nothing.
    AmpSweetSpot sweetSpot{525};
    Model model = Model::britishCrunch;
    bool isOn = true;
    EffectMix mix{100};
    Box box = Box::standard;
    Mic mic = Mic::nearCenter;

    friend bool operator==(const Amp&, const Amp&) = default;
};

} // namespace iconsequence
