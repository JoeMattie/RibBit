#pragma once

#include <cstddef>
#include <span>

namespace iconsequence {

inline constexpr std::size_t mostChordNotes = 4;

/// The chords a sound can make from one note, in the order of the choices in the control table.
enum class Chord { off, fifth, major, minor, sus2, sus4, diminished, seventh, major7, minor7, count };

/// The notes of the chord as semitones above the one played, which comes first.
std::span<const int> chordNotes(Chord chord);

} // namespace iconsequence
