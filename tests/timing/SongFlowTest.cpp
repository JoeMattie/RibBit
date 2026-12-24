// Pattern breaks, songs of several patterns, stopping and carrying on, and songs with nothing to play.
// The rules are in "Pattern breaks and the playhead" in docs/spec/feature-spec.md.

#include "tests/timing/SequencerRun.h"

#include <doctest/doctest.h>

#include <array>
#include <optional>
#include <vector>

using namespace iconsequence;

namespace {

constexpr std::array unevenBlocks{1, 700, 64, 2048, 333};

void putBreak(Pattern& pattern, int step, int track = 0)
{
    pattern.at({track, step}) = PatternBreak{};
}

/// Plays from a place in the order and compares every event with the reference.
void checkAgainstReference(const Song& song, int orderIndex, PlayOptions options, std::int64_t frames)
{
    SequencerRun run(44100, options);
    run.sequencer.play(placeInSong(song, orderIndex));
    run.frames(song, frames, unevenBlocks);

    reference::Player player(44100, {.loopPattern = options.loopPattern, .repeatSong = options.repeatSong});
    std::vector<reference::Expected> expected;
    player.play(orderIndex, 0);
    player.render(song, static_cast<int>(frames), expected);
    CHECK(run.events == expected);
}

/// The place in the order of every step that starts, read from the playhead after each short block.
std::vector<int> placesPlayed(const Song& song, PlayOptions options, int steps)
{
    SequencerRun run(48000, options);
    run.sequencer.play(placeInSong(song, 0));
    std::vector<int> places;
    for (int step = 0; step < steps; ++step) {
        run.block(song, 6000); // One step at 120 beats a minute.
        if (run.sequencer.state() != PlayState::playing)
            break;
        places.push_back(run.sequencer.position().orderIndex.value_or(-1));
    }
    return places;
}

} // namespace

TEST_CASE("a break on step N of any track leaves N - 1 steps, and the next pattern follows with no gap")
{
    for (const int shuffle : {0, 45, 100})
        for (int track = 0; track < trackCount; ++track)
            for (int breakStep = 1; breakStep < stepCount; ++breakStep) {
                CAPTURE(shuffle);
                CAPTURE(track);
                CAPTURE(breakStep);
                Song song = fullSong(120, shuffle);
                putBreak(song.patterns[0], breakStep, track);
                fillWithNotes(addTo(song));

                std::vector<reference::Expected> expected;
                const auto expectStep = [&](std::int64_t frame, int pattern, int step) {
                    for (int each = 0; each < trackCount; ++each)
                        expected.push_back({frame, each, song.patterns[pattern].at({each, step})});
                };
                // At this rate a step is 6000 frames, and 1% of shuffle makes an even step 30 frames late.
                const auto frameOfStep = [&](int step) { return step * 6000 + (step % 2 == 1 ? 30 * shuffle : 0); };
                for (int step = 0; step < breakStep; ++step)
                    expectStep(frameOfStep(step), 0, step);
                for (int step = 0; step < stepCount; ++step)
                    expectStep(frameOfStep(breakStep) + frameOfStep(step), 1, step);

                SequencerRun run(48000);
                run.sequencer.play(placeInSong(song, 0));
                run.frames(song, frameOfStep(breakStep) + frameOfStep(stepCount - 1) + 1, unevenBlocks);
                CHECK(run.events == expected);
            }
}

TEST_CASE("the earliest break counts when there are several")
{
    Song song = fullSong(120, 0);
    putBreak(song.patterns[0], 20, 0);
    putBreak(song.patterns[0], 7, 6);
    putBreak(song.patterns[0], 12, 3);
    CHECK(playedStepCount(song.patterns[0]) == 7);
    checkAgainstReference(song, 0, {}, 200000);
}

TEST_CASE("a song plays its order, with repeats and short patterns, and starts again")
{
    Song song = fullSong(173, 72);
    putBreak(song.patterns[0], 5);
    Pattern& second = addTo(song);
    fillWithNotes(second);
    putBreak(second, 1, 7);
    Pattern& third = addTo(song);
    third.at({2, 0}) = Note{.pitch = Pitch{99}};
    third.at({2, 9}) = Stop{};
    song.order = {PatternId{1}, PatternId{2}, PatternId{1}, PatternId{1}, PatternId{3}, PatternId{2}};

    for (int start = 0; start < 6; ++start) {
        CAPTURE(start);
        checkAgainstReference(song, start, {}, 1500000);
        checkAgainstReference(song, start, {.loopPattern = true}, 400000);
        checkAgainstReference(song, start, {.repeatSong = false}, 1500000);
    }
}

TEST_CASE("patterns with a break on step 1 are skipped, also at the ends of the song")
{
    Song song = fullSong(120, 0);
    putBreak(song.patterns[0], 0);
    Pattern& played = addTo(song);
    putBreak(played, 2);
    song.order = {PatternId{1}, PatternId{2}, PatternId{1}, PatternId{1}, PatternId{2}, PatternId{1}};
    CHECK(placesPlayed(song, {}, 7) == std::vector{1, 1, 4, 4, 1, 1, 4});
    CHECK(placesPlayed(song, {.repeatSong = false}, 7) == std::vector{1, 1, 4, 4});
}

TEST_CASE("play on a skipped pattern starts at the next one that has steps, going round the end")
{
    Song song = fullSong(120, 0);
    putBreak(addTo(song), 0);
    SequencerRun run(48000);
    run.sequencer.play(placeInSong(song, 1));
    run.block(song, 1);
    CHECK(run.sequencer.state() == PlayState::playing);
    CHECK(run.sequencer.position() == placeInSong(song, 0));
}

TEST_CASE("LOOP can be switched on and off while playing")
{
    Song song = fullSong(120, 0);
    putBreak(song.patterns[0], 2);
    putBreak(addTo(song), 2);
    SequencerRun run(48000);
    run.sequencer.play(placeInSong(song, 0));
    std::vector<int> places;
    for (int step = 0; step < 12; ++step) {
        run.sequencer.setOptions({.loopPattern = step >= 3 && step < 8});
        run.block(song, 6000);
        places.push_back(*run.sequencer.position().orderIndex);
    }
    CHECK(places == std::vector{0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 1, 1});
}

TEST_CASE("with nothing to play, playback ends at once and lets go of every track")
{
    Song song = fullSong(120, 0);
    putBreak(song.patterns[0], 0, 7);
    for (int extra = 0; extra < 3; ++extra)
        putBreak(addTo(song), 0, extra);

    for (const bool loopPattern : {false, true})
        for (const bool repeatSong : {false, true})
            for (int start = 0; start < 4; ++start) {
                CAPTURE(loopPattern);
                CAPTURE(repeatSong);
                CAPTURE(start);
                SequencerRun run(44100, {.loopPattern = loopPattern, .repeatSong = repeatSong});
                run.sequencer.play(placeInSong(song, start));
                run.frames(song, 10000, unevenBlocks);
                CHECK(run.sequencer.state() == PlayState::nothingToPlay);
                CHECK(run.events == everyTrackLetGo(0));
            }
}

TEST_CASE("LOOP on a pattern with no steps does not start, although other patterns could play")
{
    Song song = fullSong(120, 0);
    putBreak(addTo(song), 0);
    SequencerRun run(44100, {.loopPattern = true});
    run.sequencer.play(placeInSong(song, 1));
    run.block(song, 512);
    CHECK(run.sequencer.state() == PlayState::nothingToPlay);
    CHECK(run.events == everyTrackLetGo(0));
}

TEST_CASE("when an edit leaves nothing to play, the step plays to its end and then everything is let go")
{
    for (const bool loopPattern : {false, true}) {
        CAPTURE(loopPattern);
        Song song = fullSong(120, 0);
        SequencerRun run(48000, {.loopPattern = loopPattern});
        run.sequencer.play(placeInSong(song, 0));
        run.frames(song, 6000 * 3 + 100, unevenBlocks); // Into step 4.
        putBreak(song.patterns[0], 0);
        run.events.clear();
        run.frames(song, 5900, unevenBlocks);
        CHECK(run.sequencer.state() == PlayState::playing);
        CHECK(run.events.empty());
        run.frames(song, 20000, unevenBlocks);
        CHECK(run.sequencer.state() == PlayState::nothingToPlay);
        CHECK(run.events == everyTrackLetGo(6000 * 4));
    }
}

TEST_CASE("playback works again once there is something to play")
{
    Song song = fullSong(120, 0);
    putBreak(song.patterns[0], 0);
    SequencerRun run(48000);
    run.sequencer.play(placeInSong(song, 0));
    run.block(song, 100);
    REQUIRE(run.sequencer.state() == PlayState::nothingToPlay);
    song.patterns[0].at({0, 0}) = Note{};
    run.events.clear();
    run.block(song, 100);
    CHECK(run.events.empty());
    run.sequencer.play(placeInSong(song, 0));
    run.block(song, 100);
    CHECK(run.sequencer.state() == PlayState::playing);
    CHECK(startsOnTrack(run.events, 0) == std::vector<std::int64_t>{200});
}

TEST_CASE("stop lets go of every track and starts nothing more")
{
    const Song song = fullSong(280, 100);
    SequencerRun run(44100);
    run.sequencer.play(placeInSong(song, 0));
    run.frames(song, 50000, unevenBlocks);
    const PlayPosition stoppedAt = run.sequencer.position();
    run.events.clear();
    run.sequencer.stop();
    run.frames(song, 50000, unevenBlocks);
    CHECK(run.events == everyTrackLetGo(50000));
    CHECK(run.sequencer.position() == stoppedAt);
}

TEST_CASE("carrying on plays the stopped step again from its beginning, in exact time")
{
    const Song song = fullSong(97, 66);
    for (const int stopAfter : {1, 9000, 30001, 123456}) {
        CAPTURE(stopAfter);
        SequencerRun run(44100);
        run.sequencer.play(placeInSong(song, 0));
        run.frames(song, stopAfter, unevenBlocks);
        const PlayPosition stoppedAt = run.sequencer.position();
        run.sequencer.stop();
        run.frames(song, 777, unevenBlocks);

        const PlayPosition from = choosePlayStart(PlayFrom::whereItStopped, placeInSong(song, 0), stoppedAt);
        CHECK(from == stoppedAt);
        run.events.clear();
        run.framesDone = 0;
        run.sequencer.play(from);
        run.frames(song, 100000, unevenBlocks);

        reference::Player player(44100, {});
        std::vector<reference::Expected> expected;
        player.play(0, stoppedAt.step);
        player.render(song, 100000, expected);
        CHECK(run.events == expected);
    }
}

TEST_CASE("where Play starts: the toggle, another pattern on screen, and a rewind")
{
    Song song = fullSong(120, 0);
    addTo(song);
    const PlayPosition first = placeInSong(song, 0);
    const PlayPosition second = placeInSong(song, 1);
    const PlayPosition stoppedInFirst = placeInSong(song, 0, 13);
    CHECK(choosePlayStart(PlayFrom::patternStart, first, stoppedInFirst) == first);
    CHECK(choosePlayStart(PlayFrom::whereItStopped, first, stoppedInFirst) == stoppedInFirst);
    CHECK(choosePlayStart(PlayFrom::whereItStopped, second, stoppedInFirst) == second);
    CHECK(choosePlayStart(PlayFrom::whereItStopped, first, std::nullopt) == first);
}

TEST_CASE("a jump while playing waits until the step now playing ends")
{
    const Song song = fullSong(120, 0);
    SequencerRun run(48000);
    run.sequencer.play(placeInSong(song, 0));
    run.block(song, 1000);
    run.events.clear();
    run.sequencer.jumpTo(placeInSong(song, 0, 8));
    run.block(song, 12000);
    std::vector<reference::Expected> expected;
    for (const int step : {8, 9})
        for (int track = 0; track < trackCount; ++track)
            expected.push_back({6000 * (step - 7), track, song.patterns[0].at({track, step})});
    CHECK(run.events == expected);
}

TEST_CASE("a jump to a step after the break changes nothing")
{
    Song song = fullSong(120, 0);
    song.patterns[0].at({0, 11}) = PatternBreak{};
    addTo(song);
    SequencerRun run(48000);
    run.sequencer.play(placeInSong(song, 0));
    run.block(song, 6000 * 2);
    run.sequencer.jumpTo(placeInSong(song, 0, 19));
    run.block(song, 6000);
    CHECK(run.sequencer.position() == placeInSong(song, 0, 2));
}

TEST_CASE("carrying on from a step that is now after the break starts that pattern again")
{
    Song song = fullSong(120, 0);
    addTo(song);
    const PlayPosition stoppedAt = placeInSong(song, 0, 10);
    song.patterns[0].at({0, 4}) = PatternBreak{};
    SequencerRun run(48000);
    run.sequencer.play(choosePlayStart(PlayFrom::whereItStopped, placeInSong(song, 0), stoppedAt));
    run.block(song, 1);
    CHECK(run.sequencer.position() == placeInSong(song, 0, 0));
}
