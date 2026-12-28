#include "core/playback/PlaceInPattern.h"

#include "core/playback/Sequencer.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 44100;

/// Moves on by one slice in which no more than one step begins, and that one at its start.
int playSlice(Sequencer& sequencer, const Song& song, int mostFrames)
{
    std::vector<NoteEvent> events;
    sequencer.carryOutRequests(song, events);
    const std::int64_t due = sequencer.framesLeftInStep(song);
    const int frames = due == 0 ? mostFrames : static_cast<int>(std::min<std::int64_t>(mostFrames, due));
    sequencer.render(song, frames, events);
    return frames;
}

/// Where the first frames of the song are, in ticks from the start of their pattern.
std::vector<double> ticksOf(const Song& song, bool atHalfSpeed, int mostFrames)
{
    Sequencer sequencer(sampleRate);
    sequencer.setHalfSpeed(atHalfSpeed);
    sequencer.play(startOfSong(song));
    std::vector<double> ticks;
    while (ticks.size() < 60000) {
        const int frames = playSlice(sequencer, song, mostFrames);
        const PlaceInPattern place = sequencer.placeSince(song, frames);
        for (int frame = 0; frame < frames; ++frame)
            ticks.push_back(place.tickAt(frame));
    }
    ticks.resize(60000);
    return ticks;
}

/// A pattern of eight steps, which stands in two places of the song.
Song shortSong()
{
    Song song = songWithFourPatterns();
    slotIn(song, 0, {0, 8}) = PatternBreak{};
    song.order.push_back(Column::with(patternWithNumber(0)));
    return song;
}

std::optional<int> nextAfter(Sequencer& sequencer, const Song& song, const PlayPosition& from)
{
    sequencer.play(from);
    return sequencer.placeSince(song, playSlice(sequencer, song, 64)).nextStep;
}

} // namespace

TEST_CASE("a frame has exactly the same place in the song in blocks of any size")
{
    Song song = shortSong();
    song.tempo = Tempo{97};
    song.shuffle = Shuffle{37};
    for (const bool atHalfSpeed : {false, true}) {
        const auto ticks = ticksOf(song, atHalfSpeed, 512);
        CHECK(std::ranges::max(ticks) > (atHalfSpeed ? 800 : 1599)); // Up to the end of the pattern at full speed.
        for (const int mostFrames : {1, 64, 311})
            CHECK(ticksOf(song, atHalfSpeed, mostFrames) == ticks);
    }
}

TEST_CASE("the place in the song says which step comes next, and when none does")
{
    const Song song = shortSong();
    Sequencer sequencer(sampleRate);
    CHECK(nextAfter(sequencer, song, {0, 3}) == 4);
    CHECK(nextAfter(sequencer, song, {0, 7}) == 0); // Of the next pattern.
    CHECK(nextAfter(sequencer, song, {1, 7}) == 0); // The song begins again.
    sequencer.jumpTo({0, 5});
    CHECK(sequencer.placeSince(song, 0).nextStep == 5);

    sequencer.setOptions({.loopPattern = false, .repeatSong = false});
    CHECK(nextAfter(sequencer, song, {0, 7}) == 0);
    CHECK_FALSE(nextAfter(sequencer, song, {1, 7}).has_value());
    sequencer.jumpTo({0, 5});
    CHECK(sequencer.placeSince(song, 0).nextStep == 5);
}
