#include "RootAndScale.h"
#include "KeyLayout.h"

#include <array>
#include <initializer_list>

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
    ScaleInfo{Scale::off, "off", "Off", notes({0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11})},
    ScaleInfo{Scale::major, "major", "Major", notes({0, 2, 4, 5, 7, 9, 11})},
    ScaleInfo{Scale::minor, "minor", "Minor", notes({0, 2, 3, 5, 7, 8, 10})},
    ScaleInfo{Scale::seventh, "7", "7", notes({0, 4, 7, 10})},
    ScaleInfo{Scale::majorSeventh, "maj7", "Maj7", notes({0, 4, 7, 11})},
    ScaleInfo{Scale::minorSeventh, "min7", "Min7", notes({0, 3, 7, 10})},
    ScaleInfo{Scale::hungarianMinor, "hungarianMinor", "Hungarian Minor", notes({0, 2, 3, 6, 7, 8, 11})},
};

constexpr bool areScalesInOrder()
{
    for (std::size_t index = 0; index < scales.size(); ++index)
        if (static_cast<std::size_t>(scales[index].scale) != index)
            return false;
    return true;
}
static_assert(areScalesInOrder());

constexpr bool haveDistinctIntervals()
{
    for (std::size_t i = 0; i < scales.size(); ++i)
        for (std::size_t j = 0; j < i; ++j)
            if (scales[i].notes == scales[j].notes)
                return false;
    return true;
}
static_assert(haveDistinctIntervals());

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
