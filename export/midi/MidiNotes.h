#pragma once

#include "core/model/Song.h"

#include <cstdint>
#include <vector>

namespace iconsequence {

// All times are in ticks since the song began. A step has ticksPerStep of them.

struct MidiNote {
    int pitch = 0; ///< From 0 to 127. That is more than a note in the grid can have, because a chord can go further.
    Velocity velocity;
    std::int64_t start = 0;
    std::int64_t end = 0;
};

/// The notes that one instrument plays on one track of the song.
struct MidiTrack {
    int track = 0; ///< Counts from 0.
    InstrumentNumber instrument;
    std::vector<MidiNote> notes; ///< In the order in which they start, and those of a chord from low to high.
};

struct ColumnStart {
    int place = 0; ///< In the playing order, counted from 0.
    std::int64_t tick = 0;
};

struct MidiNotes {
    std::vector<MidiTrack> tracks; ///< By track, then by instrument. Each has a note.
    std::vector<ColumnStart> columns; ///< Those that play.
    std::int64_t end = 0;             ///< Of the last step.
};

/// The notes of the grid as the song plays them, once from its start to its end. A note lasts up to the next note or
/// stop of its track, whatever its sound does until then. Tracks that MUTE or SOLO silences are left out. When an
/// automation note opens such a track somewhere, all of its notes are in.
///
/// An arp note is its whole chord, held for as long as the note lasts. A pitch that MIDI does not have is left out. The
/// arpeggiator of an instrument changes nothing here, because it belongs to the sound.
///
/// A glide note belongs to the instrument that it goes on with, and the note before overlaps it a little. With the same
/// pitch, it only makes that note longer. So does each pitch that two chords have in common. As in playback, it is a
/// note like any other when nothing is held any more.
MidiNotes midiNotesOf(const Song& song);

} // namespace iconsequence
