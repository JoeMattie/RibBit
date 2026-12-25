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

/// One Stop for each track, in order. This is all that ending or stopping playback may do.
std::vector<reference::Expected> everyTrackLetGo(std::int64_t frame);

/// Only the note starts of one track.
std::vector<std::int64_t> startsOnTrack(std::span<const reference::Expected> events, int track);

/// Every slot of the pattern holds a note that occurs nowhere else in the song: the pitch says which
/// step it is, the instrument which of its three tracks and the velocity which pattern.
void fillWithNotes(Pattern& pattern);

/// One column with four patterns full of notes, played in a loop.
Song fullSong(int tempo, int shuffle);

/// Adds a pattern to the song, and to the end of its order a place where it stands alone in the first row.
Pattern& addTo(Song& song);

/// Starts at step 1 of a place in the order.
PlayPosition placeInSong(const Song& song, int place, int step = 0);

/// Another place with the same patterns.
Column again(const Column& column);

} // namespace iconsequence
