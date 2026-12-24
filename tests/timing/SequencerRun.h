#pragma once

#include "core/playback/Sequencer.h"
#include "tests/timing/ReferencePlayer.h"

#include <cstdint>
#include <span>
#include <vector>

namespace iconsequence {

/// Drives the real sequencer block by block and writes down what it does, in frames since the start.
class SequencerRun {
public:
    explicit SequencerRun(int sampleRate, PlayOptions options = {}) : sequencer(sampleRate)
    {
        sequencer.setOptions(options);
    }

    void block(const Song& song, int frameCount);

    /// Renders this many frames in blocks of these sizes, taken in turn. The last one is cut to fit.
    void frames(const Song& song, std::int64_t frameCount, std::span<const int> blockSizes);

    Sequencer sequencer;
    std::vector<reference::Expected> events;
    std::int64_t framesDone = 0;

private:
    std::vector<NoteEvent> blockEvents;
};

/// Only the note starts of one track.
std::vector<std::int64_t> startsOnTrack(std::span<const reference::Expected> events, int track);

/// Every slot of the pattern holds a note. The pitch says which step it is, from 40 up.
void fillWithNotes(Pattern& pattern);

/// One pattern full of notes, played in a loop.
Song fullSong(int tempo, int shuffle);

/// Adds a pattern to the song and to the end of its order.
Pattern& addTo(Song& song);

/// Starts at step 1 of a place in the order.
PlayPosition placeInSong(const Song& song, int orderIndex, int step = 0);

} // namespace iconsequence
