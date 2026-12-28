#pragma once

#include "core/model/Song.h"

#include <cstddef>
#include <vector>

namespace iconsequence {

/// A MIDI file has no more of them. Tracks after that share one with another track.
inline constexpr int midiChannelCount = 16;

struct MidiFile {
    std::vector<std::byte> bytes;
    int tracksWithNotes = 0;
};

/// The whole song as a standard MIDI file, with a track for each pair of track and instrument. See midiNotesOf().
/// It takes a moment for a long song. whyNoNotesToExport() must find nothing.
MidiFile makeMidiFile(const Song& song);

} // namespace iconsequence
