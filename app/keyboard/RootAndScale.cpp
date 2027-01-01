#include "RootAndScale.h"
#include "KeyLayout.h"

#include <array>
#include <initializer_list>
#include <string_view>

namespace iconsequence {

namespace {

constexpr unsigned notes(std::initializer_list<int> semitones)
{
    unsigned bits = 0;
    for (const int semitone : semitones)
        bits |= 1u << semitone;
    return bits;
}

constexpr std::array scales{
    ScaleInfo{Scale::off, "off", "Off", "", notes({0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11})},
    ScaleInfo{Scale::major, "major", "Major", "Diatonic", notes({0, 2, 4, 5, 7, 9, 11})},
    ScaleInfo{Scale::minor, "minor", "Minor", "Diatonic", notes({0, 2, 3, 5, 7, 8, 10})},
    ScaleInfo{Scale::seventh, "7", "7", "Chords", notes({0, 4, 7, 10})},
    ScaleInfo{Scale::majorSeventh, "maj7", "Maj7", "Chords", notes({0, 4, 7, 11})},
    ScaleInfo{Scale::minorSeventh, "min7", "Min7", "Chords", notes({0, 3, 7, 10})},
    ScaleInfo{Scale::hungarianMinor, "hungarianMinor", "Hungarian Minor", "Double harmonic",
              notes({0, 2, 3, 6, 7, 8, 11})},
    ScaleInfo{Scale::dorian, "dorian", "Dorian", "Diatonic", notes({0, 2, 3, 5, 7, 9, 10})},
    ScaleInfo{Scale::phrygian, "phrygian", "Phrygian", "Diatonic", notes({0, 1, 3, 5, 7, 8, 10})},
    ScaleInfo{Scale::lydian, "lydian", "Lydian", "Diatonic", notes({0, 2, 4, 6, 7, 9, 11})},
    ScaleInfo{Scale::mixolydian, "mixolydian", "Mixolydian", "Diatonic", notes({0, 2, 4, 5, 7, 9, 10})},
    ScaleInfo{Scale::locrian, "locrian", "Locrian", "Diatonic", notes({0, 1, 3, 5, 6, 8, 10})},
    ScaleInfo{Scale::harmonicMinor, "harmonicMinor", "Harmonic Minor", "Harmonic minor", notes({0, 2, 3, 5, 7, 8, 11})},
    ScaleInfo{Scale::locrianNatural6, "locrianNatural6", "Locrian Natural 6", "Harmonic minor",
              notes({0, 1, 3, 5, 6, 9, 10})},
    ScaleInfo{Scale::ionianAugmented, "ionianAugmented", "Ionian Augmented", "Harmonic minor",
              notes({0, 2, 4, 5, 8, 9, 11})},
    ScaleInfo{Scale::dorianSharp4, "dorianSharp4", "Dorian #4", "Harmonic minor", notes({0, 2, 3, 6, 7, 9, 10})},
    ScaleInfo{Scale::phrygianDominant, "phrygianDominant", "Phrygian Dominant", "Harmonic minor",
              notes({0, 1, 4, 5, 7, 8, 10})},
    ScaleInfo{Scale::lydianSharp2, "lydianSharp2", "Lydian #2", "Harmonic minor", notes({0, 3, 4, 6, 7, 9, 11})},
    ScaleInfo{Scale::ultraLocrian, "ultraLocrian", "Ultra Locrian", "Harmonic minor", notes({0, 1, 3, 4, 6, 8, 9})},
    ScaleInfo{Scale::melodicMinor, "melodicMinor", "Melodic Minor", "Melodic minor", notes({0, 2, 3, 5, 7, 9, 11})},
    ScaleInfo{Scale::dorianFlat2, "dorianFlat2", "Dorian b2", "Melodic minor", notes({0, 1, 3, 5, 7, 9, 10})},
    ScaleInfo{Scale::lydianAugmented, "lydianAugmented", "Lydian Augmented", "Melodic minor",
              notes({0, 2, 4, 6, 8, 9, 11})},
    ScaleInfo{Scale::lydianDominant, "lydianDominant", "Lydian Dominant", "Melodic minor",
              notes({0, 2, 4, 6, 7, 9, 10})},
    ScaleInfo{Scale::mixolydianFlat6, "mixolydianFlat6", "Mixolydian b6", "Melodic minor",
              notes({0, 2, 4, 5, 7, 8, 10})},
    ScaleInfo{Scale::locrianNatural2, "locrianNatural2", "Locrian Natural 2", "Melodic minor",
              notes({0, 2, 3, 5, 6, 8, 10})},
    ScaleInfo{Scale::altered, "altered", "Altered", "Melodic minor", notes({0, 1, 3, 4, 6, 8, 10})},
    ScaleInfo{Scale::harmonicMajor, "harmonicMajor", "Harmonic Major", "Harmonic major", notes({0, 2, 4, 5, 7, 8, 11})},
    ScaleInfo{Scale::dorianFlat5, "dorianFlat5", "Dorian b5", "Harmonic major", notes({0, 2, 3, 5, 6, 9, 10})},
    ScaleInfo{Scale::phrygianFlat4, "phrygianFlat4", "Phrygian b4", "Harmonic major", notes({0, 1, 3, 4, 7, 8, 10})},
    ScaleInfo{Scale::lydianFlat3, "lydianFlat3", "Lydian b3", "Harmonic major", notes({0, 2, 3, 6, 7, 9, 11})},
    ScaleInfo{Scale::mixolydianFlat2, "mixolydianFlat2", "Mixolydian b2", "Harmonic major",
              notes({0, 1, 4, 5, 7, 9, 10})},
    ScaleInfo{Scale::lydianAugmentedSharp2, "lydianAugmentedSharp2", "Lydian Augmented #2", "Harmonic major",
              notes({0, 3, 4, 6, 8, 9, 11})},
    ScaleInfo{Scale::locrianDoubleFlat7, "locrianDoubleFlat7", "Locrian bb7", "Harmonic major",
              notes({0, 1, 3, 5, 6, 8, 9})},
    ScaleInfo{Scale::doubleHarmonicMajor, "doubleHarmonicMajor", "Double Harmonic Major", "Double harmonic",
              notes({0, 1, 4, 5, 7, 8, 11})},
    ScaleInfo{Scale::lydianSharp2Sharp6, "lydianSharp2Sharp6", "Lydian #2 #6", "Double harmonic",
              notes({0, 3, 4, 6, 7, 10, 11})},
    ScaleInfo{Scale::ultraphrygian, "ultraphrygian", "Ultraphrygian", "Double harmonic", notes({0, 1, 3, 4, 7, 8, 9})},
    ScaleInfo{Scale::oriental, "oriental", "Oriental", "Double harmonic", notes({0, 1, 4, 5, 6, 9, 10})},
    ScaleInfo{Scale::ionianAugmentedSharp2, "ionianAugmentedSharp2", "Ionian Augmented #2", "Double harmonic",
              notes({0, 3, 4, 5, 8, 9, 11})},
    ScaleInfo{Scale::locrianDoubleFlat3DoubleFlat7, "locrianDoubleFlat3DoubleFlat7", "Locrian bb3 bb7", "Double harmonic",
              notes({0, 1, 2, 5, 6, 8, 9})},
    ScaleInfo{Scale::majorPentatonic, "majorPentatonic", "Major Pentatonic", "Pentatonic and blues",
              notes({0, 2, 4, 7, 9})},
    ScaleInfo{Scale::egyptian, "egyptian", "Egyptian", "Pentatonic and blues", notes({0, 2, 5, 7, 10})},
    ScaleInfo{Scale::manGong, "manGong", "Man Gong", "Pentatonic and blues", notes({0, 3, 5, 8, 10})},
    ScaleInfo{Scale::ritusen, "ritusen", "Ritusen", "Pentatonic and blues", notes({0, 2, 5, 7, 9})},
    ScaleInfo{Scale::minorPentatonic, "minorPentatonic", "Minor Pentatonic", "Pentatonic and blues",
              notes({0, 3, 5, 7, 10})},
    ScaleInfo{Scale::majorBlues, "majorBlues", "Major Blues", "Pentatonic and blues", notes({0, 2, 3, 4, 7, 9})},
    ScaleInfo{Scale::minorBlues, "minorBlues", "Minor Blues", "Pentatonic and blues", notes({0, 3, 5, 6, 7, 10})},
    ScaleInfo{Scale::wholeTone, "wholeTone", "Whole Tone", "Symmetric", notes({0, 2, 4, 6, 8, 10})},
    ScaleInfo{Scale::wholeHalfDiminished, "wholeHalfDiminished", "Whole Half Diminished", "Symmetric",
              notes({0, 2, 3, 5, 6, 8, 9, 11})},
    ScaleInfo{Scale::halfWholeDiminished, "halfWholeDiminished", "Half Whole Diminished", "Symmetric",
              notes({0, 1, 3, 4, 6, 7, 9, 10})},
    ScaleInfo{Scale::augmented, "augmented", "Augmented", "Symmetric", notes({0, 3, 4, 7, 8, 11})},
    ScaleInfo{Scale::tritone, "tritone", "Tritone", "Symmetric", notes({0, 1, 4, 6, 7, 10})},
    ScaleInfo{Scale::bebopMajor, "bebopMajor", "Bebop Major", "Bebop", notes({0, 2, 4, 5, 7, 8, 9, 11})},
    ScaleInfo{Scale::bebopMinor, "bebopMinor", "Bebop Minor", "Bebop", notes({0, 2, 3, 4, 5, 7, 9, 10})},
    ScaleInfo{Scale::bebopDominant, "bebopDominant", "Bebop Dominant", "Bebop", notes({0, 2, 4, 5, 7, 9, 10, 11})},
    ScaleInfo{Scale::bebopMelodicMinor, "bebopMelodicMinor", "Bebop Melodic Minor", "Bebop",
              notes({0, 2, 3, 5, 7, 8, 9, 11})},
    ScaleInfo{Scale::hirajoshi, "hirajoshi", "Hirajoshi", "Other pentatonics", notes({0, 2, 3, 7, 8})},
    ScaleInfo{Scale::inSen, "inSen", "In Sen", "Other pentatonics", notes({0, 1, 5, 7, 10})},
    ScaleInfo{Scale::iwato, "iwato", "Iwato", "Other pentatonics", notes({0, 1, 5, 6, 10})},
    ScaleInfo{Scale::kumoi, "kumoi", "Kumoi", "Other pentatonics", notes({0, 2, 5, 7, 8})},
    ScaleInfo{Scale::pelog, "pelog", "Pelog", "Other pentatonics", notes({0, 1, 3, 7, 8})},
    ScaleInfo{Scale::persian, "persian", "Persian", "Other scales", notes({0, 1, 4, 5, 6, 8, 11})},
    ScaleInfo{Scale::hungarianMajor, "hungarianMajor", "Hungarian Major", "Other scales",
              notes({0, 3, 4, 6, 7, 9, 10})},
    ScaleInfo{Scale::neapolitanMajor, "neapolitanMajor", "Neapolitan Major", "Other scales",
              notes({0, 1, 3, 5, 7, 9, 11})},
    ScaleInfo{Scale::neapolitanMinor, "neapolitanMinor", "Neapolitan Minor", "Other scales",
              notes({0, 1, 3, 5, 7, 8, 11})},
    ScaleInfo{Scale::enigmatic, "enigmatic", "Enigmatic", "Other scales", notes({0, 1, 4, 6, 8, 10, 11})},
    ScaleInfo{Scale::prometheus, "prometheus", "Prometheus", "Other scales", notes({0, 2, 4, 6, 9, 10})},
};

constexpr bool areScalesInOrder()
{
    for (std::size_t index = 0; index < scales.size(); ++index)
        if (static_cast<std::size_t>(scales[index].scale) != index)
            return false;
    return true;
}
static_assert(areScalesInOrder());

constexpr bool haveDistinctIntervalsAndKeys()
{
    for (std::size_t i = 0; i < scales.size(); ++i)
        for (std::size_t j = 0; j < i; ++j)
            if (scales[i].notes == scales[j].notes || std::string_view(scales[i].key) == scales[j].key)
                return false;
    return true;
}
static_assert(haveDistinctIntervalsAndKeys());

int semitonesAbove(int root, Pitch pitch)
{
    return (pitch.value() - Pitch::lowest - root + semitonesPerOctave) % semitonesPerOctave;
}

} // namespace

std::span<const ScaleInfo> scaleTable()
{
    return scales;
}

bool RootAndScale::isRoot(Pitch pitch) const
{
    return semitonesAbove(root, pitch) == 0;
}

bool RootAndScale::contains(Pitch pitch) const
{
    return (scales.at(static_cast<std::size_t>(scale)).notes >> semitonesAbove(root, pitch) & 1u) != 0;
}

} // namespace iconsequence
