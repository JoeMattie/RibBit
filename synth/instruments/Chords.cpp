#include "synth/instruments/Chords.h"

#include <array>

namespace iconsequence {

std::span<const int> chordNotes(Chord chord)
{
    static constexpr std::array single{0};
    static constexpr std::array fifth{0, 7, 12};
    static constexpr std::array major{0, 4, 7};
    static constexpr std::array minor{0, 3, 7};
    static constexpr std::array sus2{0, 2, 7};
    static constexpr std::array sus4{0, 5, 7};
    static constexpr std::array diminished{0, 3, 6};
    static constexpr std::array seventh{0, 4, 7, 10};
    static constexpr std::array major7{0, 4, 7, 11};
    static constexpr std::array minor7{0, 3, 7, 10};
    static_assert(minor7.size() <= mostChordNotes);

    switch (chord) {
    case Chord::off:
        return single;
    case Chord::fifth:
        return fifth;
    case Chord::major:
        return major;
    case Chord::minor:
        return minor;
    case Chord::sus2:
        return sus2;
    case Chord::sus4:
        return sus4;
    case Chord::diminished:
        return diminished;
    case Chord::seventh:
        return seventh;
    case Chord::major7:
        return major7;
    case Chord::minor7:
        return minor7;
    case Chord::count:
        break;
    }
    return single;
}

} // namespace iconsequence
