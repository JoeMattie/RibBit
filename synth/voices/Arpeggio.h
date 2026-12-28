#pragma once

#include "core/model/Pattern.h"
#include "synth/instruments/ControlTable.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace iconsequence {

/// The pitches of a note, up to five. The first is the note itself, and the others are those of an arp note, or else
/// those of the instrument. They take turns, over and over, and a HeldNote says when. Or they sound all at once.
class Arpeggio {
public:
    static constexpr std::size_t mostPitches = ArpPitches::count;

    void start(const Note& note, const OscillatorSound& sound);

    /// The first pitch slides to the first one of the new note, the second to the second, and so on.
    void slideTo(const Note& note);

    /// The note has this chord from now on.
    void changeChord(const ArpPitches& chord) { own = chord; }

    /// Takes in the settings of now. When the pitches begin to take turns, the first one is the first.
    void aimAt(const OscillatorSound& sound);

    /// How much of the last slide is over, from 0 to 1.
    void setSlid(double share) { slid = share; }

    /// Whether there are more than one that do not sound at once.
    bool takesTurns() const { return wanted.count > 1 && !isTogether; }
    void nextTurn() { ++turn; }
    std::uint64_t turnsBefore() const { return turn; }

    /// It has had its turn, and rings out as it is, whatever happens to the others.
    void stay() { stays = true; }

    /// How many pitches sound at once. 1 when they take turns, and when there is none or only one.
    std::size_t together() const { return isTogether && wanted.count > 1 ? wanted.count : 1; }

    /// How far a pitch is from the note now. Without a place, it is the one whose turn it is, or the first of those
    /// that sound at once. 0 while there are none.
    double semitones(std::size_t place) const;
    double semitones() const;

private:
    struct Pitches {
        std::array<double, mostPitches> semitones{}; ///< Without the ones that are off.
        std::size_t count = 0;
    };
    Pitches wantedFrom(const OscillatorSound& sound) const;

    std::optional<ArpPitches> own; ///< Of an arp note.
    Pitches wanted;
    Pitches slideFrom;
    double slid = 1;
    bool isTogether = false;
    bool stays = false;
    std::uint64_t turn = 0; ///< Counted from 0, and always 0 while they take none.
};

/// Whether a run of pitches comes from this note.
bool takesTurns(const Note& note, const OscillatorSound& sound);

} // namespace iconsequence
