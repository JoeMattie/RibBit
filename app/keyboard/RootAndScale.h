#pragma once

#include "core/model/Values.h"

#include <span>

namespace iconsequence {

/// Which notes the two rows show as light keys. Off shows all of them.
///
/// To add one, add a name here and a row to the table in RootAndScale.cpp.
enum class Scale {
    off,
    major,
    minor,
    seventh,
    majorSeventh,
    minorSeventh,
    hungarianMinor,
    dorian,
    phrygian,
    lydian,
    mixolydian,
    locrian,
    harmonicMinor,
    locrianNatural6,
    ionianAugmented,
    dorianSharp4,
    phrygianDominant,
    lydianSharp2,
    ultraLocrian,
    melodicMinor,
    dorianFlat2,
    lydianAugmented,
    lydianDominant,
    mixolydianFlat6,
    locrianNatural2,
    altered,
    harmonicMajor,
    dorianFlat5,
    phrygianFlat4,
    lydianFlat3,
    mixolydianFlat2,
    lydianAugmentedSharp2,
    locrianDoubleFlat7,
    doubleHarmonicMajor,
    lydianSharp2Sharp6,
    ultraphrygian,
    oriental,
    ionianAugmentedSharp2,
    locrianDoubleFlat3DoubleFlat7,
    majorPentatonic,
    egyptian,
    manGong,
    ritusen,
    minorPentatonic,
    majorBlues,
    minorBlues,
    wholeTone,
    wholeHalfDiminished,
    halfWholeDiminished,
    augmented,
    tritone,
    bebopMajor,
    bebopMinor,
    bebopDominant,
    bebopMelodicMinor,
    hirajoshi,
    inSen,
    iwato,
    kumoi,
    pelog,
    persian,
    hungarianMajor,
    neapolitanMajor,
    neapolitanMinor,
    enigmatic,
    prometheus,
};

struct ScaleInfo {
    Scale scale;
    const char* key; ///< Names it in the settings file. Never change it once a release has used it.
    const char* label;
    const char* group;
    unsigned notes; ///< One bit for each semitone above the root.
};

/// Every scale, in the order of the Scale list.
std::span<const ScaleInfo> scaleTable();

struct RootAndScale {
    int root = 0; ///< In semitones above C.
    Scale scale = Scale::major;

    bool isRoot(Pitch) const;
    bool contains(Pitch) const;

    friend bool operator==(const RootAndScale&, const RootAndScale&) = default;
};

} // namespace iconsequence
