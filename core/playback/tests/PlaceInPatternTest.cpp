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

TEST_CASE("the place in the song says where its pattern begins and that of the next step, also in a part of a song")
{
    Song song = songWithFourPatterns();
    song.shuffle = Shuffle{37};
    slotIn(song, 0, {0, 7}) = PatternBreak{}; // An odd number of steps, so the shuffle makes the pattern longer.
    song.order = inFirstRow({patternWithNumber(0), patternWithNumber(1), patternWithNumber(0)});
    const PatternStart second{7, 7 * ticksPerStep + 37};
    const PatternStart third{39, 39 * ticksPerStep + 37};
    const PatternStart end{46, 46 * ticksPerStep + 2 * 37};
    const std::vector<PatternStart> starts = startsOfPatterns(song);
    CHECK(starts == std::vector{PatternStart{}, second, third, end});

    Sequencer sequencer(sampleRate);
    const auto placeAt = [&](const PlayPosition& from) {
        sequencer.play(from);
        return sequencer.placeSince(song, playSlice(sequencer, song, 64), starts);
    };
    const auto check = [](const PlaceInPattern& place, const PatternStart& start, const PatternStart& next) {
        CHECK(place.start == start);
        CHECK(place.nextStart == next);
    };
    check(placeAt({1, 3}), second, second);
    check(placeAt({1, 31}), second, third);
    check(placeAt({2, 6}), third, {}); // The song begins again.
    sequencer.setOptions({.loopPattern = true});
    check(placeAt({1, 31}), second, second);
    sequencer.jumpTo({2, 1});
    check(sequencer.placeSince(song, 0, starts), second, third);
    sequencer.setDirection(PlayDirection::backwards);
    sequencer.setOptions({});
    check(placeAt({2, 0}), third, second);

    const std::vector<Column> before(song.order.begin(), song.order.begin() + 2);
    song.order.erase(song.order.begin(), song.order.begin() + 2);
    CHECK(startsOfPatterns(song, before) == std::vector{third, end});
}

TEST_CASE("the place in the song tells a step that simply follows from a jump to the same number")
{
    const Song song = shortSong();
    Sequencer sequencer(sampleRate);
    const auto playUpTo = [&](int step) {
        while (sequencer.position().step != step)
            playSlice(sequencer, song, 512);
        return sequencer.placeSince(song, 0);
    };
    sequencer.play({0, 2});
    const auto before = playUpTo(3);
    CHECK(before.goesOn);
    CHECK(playUpTo(4).stretch == before.stretch);

    sequencer.jumpToPlace(1);
    const auto asked = sequencer.placeSince(song, 0);
    CHECK(asked.nextStep == 5);
    CHECK_FALSE(asked.goesOn);
    CHECK(asked.stretch == before.stretch);
    const auto after = playUpTo(5);
    CHECK(sequencer.position().place == 1);
    CHECK(after.goesOn);
    CHECK(after.stretch != before.stretch);

    const auto last = playUpTo(7);
    CHECK_FALSE(last.goesOn); // The next pattern comes.
    CHECK(last.stretch == after.stretch);
    CHECK(playUpTo(0).stretch != last.stretch);
}
