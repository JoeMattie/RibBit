// Each test here shows a bug that is not fixed yet, so it is marked should_fail and the suite stays
// green. Once the bug is fixed, the suite goes red until that mark is taken off.

#include "tests/timing/SequencerRun.h"

#include <doctest/doctest.h>

#include <vector>

using namespace iconsequence;

TEST_CASE("T4: taking the playing pattern out of the order does not trap playback in it" * doctest::should_fail())
{
    Song song = fullSong(120, 0);
    const Pattern& second = addTo(song);
    SequencerRun run(48000);
    run.sequencer.play(placeInSong(song, 0));
    run.block(song, 6000 * 3);
    song.order.erase(song.order.begin());
    run.block(song, 6000 * 100);
    CHECK(run.sequencer.position().pattern == second.id);
}

TEST_CASE("T6: after a tempo change, a step due exactly between two samples still takes the later one" * doctest::should_fail())
{
    Song song = fullSong(100, 0);
    SequencerRun run(44100);
    run.sequencer.play(placeInSong(song, 0));
    run.block(song, 1536);
    song.tempo = Tempo{120};
    run.block(song, 6000);
    // 1536 samples at 100 are 1536 / 6615 of a step. The rest at 120 is 5512.5 x (1 - 1536 / 6615) = 4232.5.
    CHECK(startsOnTrack(run.events, 0) == std::vector<std::int64_t>{0, 1536 + 4233});
}

TEST_CASE("T7: a pattern played outside the order says that there is nothing to play, not that the song ended" * doctest::should_fail())
{
    Song song = fullSong(120, 0);
    const PatternId shown = addTo(song).id;
    song.order.pop_back();
    SequencerRun run(48000);
    run.sequencer.play({shown, std::nullopt, 0});
    run.block(song, 100);
    song.patterns[1].at({0, 0}) = PatternBreak{};
    run.block(song, 6000);
    CHECK(run.sequencer.state() == PlayState::nothingToPlay);
}
