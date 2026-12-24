// How long notes are heard: "How long notes last" in docs/spec/feature-spec.md. The random sessions in
// EditWhilePlayingTest.cpp compare the same with a model. Steps and tracks count from 0 here.

#include "tests/timing/HeardNotes.h"
#include "tests/timing/SequencerRun.h"

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

using namespace iconsequence;

namespace {

constexpr int stepFrames = 6000; // At 120 beats a minute and 48000 samples a second, without shuffle.
constexpr std::array unevenBlocks{1, 700, 64, 2048, 333};

constexpr Note plain{.pitch = Pitch{60}};
constexpr Note bending{.pitch = Pitch{67}, .instrument = InstrumentNumber{2}, .glide = true};

/// One track: N is a note, G a glide note, = a mark, | a break and . an empty slot.
void write(Pattern& pattern, int track, std::string_view slots)
{
    int step = 0;
    for (const char slot : slots)
        pattern.at({track, step++}) = slot == 'N' ? Slot{plain}
            : slot == 'G'                         ? Slot{bending}
            : slot == '='                         ? Slot{Hold{}}
            : slot == '|'                         ? Slot{PatternBreak{}}
                                                  : Slot{Empty{}};
}

/// A song that plays these patterns once each, with only track 0 filled.
Song songOf(std::initializer_list<std::string_view> patterns)
{
    Song song = makeNewSong();
    for (std::size_t extra = 1; extra < patterns.size(); ++extra)
        addTo(song);
    std::size_t number = 0;
    for (const std::string_view slots : patterns)
        write(song.patterns[number++], 0, slots);
    return song;
}

std::vector<HeardNote> notesOf(SequencerRun& run) { return heardFrom(run.events); }

std::vector<HeardNote> play(const Song& song, int steps, PlayOptions options = {})
{
    SequencerRun run(48000, options);
    run.sequencer.play(placeInSong(song, 0));
    run.frames(song, std::int64_t{steps} * stepFrames, unevenBlocks);
    return notesOf(run);
}

HeardNote sound(std::int64_t start, std::optional<std::int64_t> end)
{
    return {.start = start, .note = plain, .end = end};
}

} // namespace

TEST_CASE("a note lasts one step, and three marks after it make four steps, which is half a second")
{
    CHECK(play(songOf({"N...N===.N"}), 11)
        == std::vector{sound(0, 6000), sound(24000, 48000), sound(54000, 60000)});
}

TEST_CASE("a note ends exactly where the next step starts as played, so shuffle makes odd steps longer than even ones")
{
    Song song = songOf({"N.N=..N"});
    write(song.patterns[0], 1, ".N..N=");
    song.shuffle = Shuffle{100}; // Every second step comes 3000 samples late.
    const std::vector<HeardNote> heard = play(song, 10);
    REQUIRE(heard.size() == 5);
    CHECK(heard[0] == sound(0, 9000));
    CHECK(heard[1] == sound(12000, 24000));
    CHECK(heard[2] == sound(36000, 45000));
    CHECK(heard[3].start == 9000);
    CHECK(heard[3].end == 12000);
    CHECK(heard[4].start == 24000);
    CHECK(heard[4].end == 36000);
}

TEST_CASE("marks without a sound before them are silent, and a mark never brings a sound back")
{
    CHECK(play(songOf({"==..N.==="}), 10) == std::vector{sound(4 * stepFrames, 5 * stepFrames)});
}

TEST_CASE("only the order in which steps play counts, also over a break and into the next pattern")
{
    SUBCASE("a tail goes on in a run from step 1")
    {
        CHECK(play(songOf({".N==|", "==."}), 9) == std::vector{sound(6000, 6 * stepFrames)});
    }
    SUBCASE("a break ends the note when the next pattern starts with an empty slot")
    {
        CHECK(play(songOf({".N==|", ".=="}), 9) == std::vector{sound(6000, 4 * stepFrames)});
    }
    SUBCASE("a break on another track ends the note in the same way, and the marks after it do not count")
    {
        Song song = songOf({"N=====", "."});
        write(song.patterns[0], 5, "...|");
        CHECK(play(song, 6) == std::vector{sound(0, 3 * stepFrames)});
    }
    SUBCASE("a pattern of nothing but marks lets the note through to the one after it")
    {
        CHECK(play(songOf({"N|", "===|", "=."}), 7) == std::vector{sound(0, 5 * stepFrames)});
    }
    SUBCASE("a pattern in a loop goes on with its own last note, but the first time round its marks are silent")
    {
        CHECK(play(songOf({"==.N|"}), 9, {.loopPattern = true})
            == std::vector{sound(3 * stepFrames, 6 * stepFrames), sound(7 * stepFrames, std::nullopt)});
    }
}

TEST_CASE("a glide note bends the sound that touches it, and starts a sound of its own after a gap")
{
    const auto bentAt = [](std::int64_t start, std::vector<std::int64_t> frames, std::int64_t end) {
        HeardNote note = sound(start, end);
        for (const std::int64_t frame : frames)
            note.bends.push_back({frame, bending});
        return note;
    };
    SUBCASE("right after a note, after its tail, and twice in a row")
    {
        CHECK(play(songOf({"NG.N==G=G."}), 11)
            == std::vector{bentAt(0, {6000}, 12000), bentAt(18000, {36000, 48000}, 54000)});
    }
    SUBCASE("after a gap")
    {
        CHECK(play(songOf({"N.G=."}), 6)
            == std::vector{sound(0, 6000), HeardNote{.start = 12000, .note = bending, .end = 24000}});
    }
    SUBCASE("as the first step of the next pattern, over a break")
    {
        CHECK(play(songOf({"N|", "G="}), 5) == std::vector{bentAt(0, {6000}, 18000)});
    }
}

TEST_CASE("after a jump, the slot it leads to decides whether the sound goes on")
{
    const Song song = songOf({"N===============", "....=G.."});
    SequencerRun run(48000);
    run.sequencer.play(placeInSong(song, 0));
    run.block(song, stepFrames + 100);
    SUBCASE("a mark in the middle of another pattern")
    {
        run.sequencer.jumpTo(placeInSong(song, 1, 4));
        run.block(song, 4 * stepFrames);
        HeardNote note = sound(0, 4 * stepFrames);
        note.bends.push_back({3 * stepFrames, bending});
        CHECK(notesOf(run) == std::vector{note});
    }
    SUBCASE("a glide note")
    {
        run.sequencer.jumpTo(placeInSong(song, 1, 5));
        run.block(song, 3 * stepFrames);
        HeardNote note = sound(0, 3 * stepFrames);
        note.bends.push_back({2 * stepFrames, bending});
        CHECK(notesOf(run) == std::vector{note});
    }
    SUBCASE("an empty slot, although a mark stands before it")
    {
        run.sequencer.jumpTo(placeInSong(song, 1, 6));
        run.block(song, 3 * stepFrames);
        CHECK(notesOf(run) == std::vector{sound(0, 2 * stepFrames)});
    }
    SUBCASE("back into its own tail")
    {
        run.sequencer.jumpTo(placeInSong(song, 0, 1));
        run.block(song, 14 * stepFrames);
        CHECK(notesOf(run) == std::vector{sound(0, std::nullopt)});
    }
}
