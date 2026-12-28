#include "tests/support/Songs.h"
#include "tests/timing/SequencerRun.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <variant>

namespace iconsequence {

void SequencerRun::block(const Song& song, int frameCount)
{
    blockEvents.clear();
    sequencer.render(song, frameCount, blockEvents);
    int earliest = 0;
    for (const NoteEvent& event : blockEvents) {
        if (event.frame < earliest || event.frame >= frameCount)
            FAIL("event at frame " << event.frame << " of a block of " << frameCount << ", after one at " << earliest);
        earliest = event.frame;
        const auto* start = std::get_if<NoteStart>(&event.action);
        events.push_back({framesDone + event.frame, event.track, start ? Slot{start->note} : Slot{Stop{}}});
    }
    framesDone += frameCount;
}

void SequencerRun::frames(const Song& song, std::int64_t frameCount, std::span<const int> blockSizes)
{
    const std::int64_t end = framesDone + frameCount;
    for (std::size_t turn = 0; framesDone < end; ++turn)
        block(song, static_cast<int>(std::min<std::int64_t>(blockSizes[turn % blockSizes.size()], end - framesDone)));
}

std::vector<reference::Expected> everyTrackLetGo(std::int64_t frame)
{
    std::vector<reference::Expected> events;
    for (int track = 0; track < trackCount; ++track)
        events.push_back({frame, track, Stop{}});
    return events;
}

std::vector<std::int64_t> startsOnTrack(std::span<const reference::Expected> events, int track)
{
    std::vector<std::int64_t> frames;
    for (const reference::Expected& event : events)
        if (event.track == track && std::holds_alternative<Note>(event.slot))
            frames.push_back(event.frame);
    return frames;
}

void fillWithNotes(Pattern& pattern)
{
    for (int track = 0; track < tracksInPattern; ++track)
        for (int step = 0; step < stepCount; ++step)
            pattern.at({track, step}) = Note{
                .pitch = Pitch{40 + step},
                .instrument = InstrumentNumber{track + 1},
                .velocity = Velocity{static_cast<int>(pattern.id)}};
}

Song fullSong(int tempo, int shuffle)
{
    Song song = songWithFourPatterns();
    song.tempo = Tempo{tempo};
    song.shuffle = Shuffle{shuffle};
    for (Pattern& pattern : song.patterns)
        fillWithNotes(pattern);
    return song;
}

Pattern& addTo(Song& song)
{
    Pattern pattern;
    pattern.id = patternWithNumber(static_cast<int>(song.patterns.size()));
    song.order.push_back(Column::with(pattern.id));
    return song.patterns.emplace_back(pattern);
}

PlayPosition placeInSong(const Song& song, int place, int step)
{
    if (place < 0 || place >= static_cast<int>(song.order.size()))
        throw std::logic_error("the test song has no such place");
    return {place, step};
}

Column again(const Column& column)
{
    return {.patterns = column.patterns};
}

} // namespace iconsequence
