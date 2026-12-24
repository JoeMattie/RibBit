// Each test here shows a bug that is not fixed yet, so it is marked should_fail and the suite stays
// green. Once the bug is fixed the test "fails to fail": delete its should_fail mark in the same change.

#include "synth/engine/SongPlayer.h"
#include "tests/timing/SequencerRun.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <memory>
#include <vector>

using namespace iconsequence;

TEST_CASE("T1: a jump while playing waits until the step now playing ends" * doctest::should_fail())
{
    const Song song = fullSong(120, 0);
    SequencerRun run(48000);
    run.sequencer.play(placeInSong(song, 0));
    run.block(song, 1000);
    run.sequencer.play(placeInSong(song, 0, 8));
    run.block(song, 12000);
    CHECK(startsOnTrack(run.events, 0) == std::vector<std::int64_t>{0, 6000, 12000});
}

TEST_CASE("T2: a jump to a step after the break changes nothing" * doctest::should_fail())
{
    Song song = fullSong(120, 0);
    song.patterns[0].at({0, 11}) = PatternBreak{};
    addTo(song);
    SequencerRun run(48000);
    run.sequencer.play(placeInSong(song, 0));
    run.block(song, 6000 * 2);
    run.sequencer.play(placeInSong(song, 0, 19));
    run.block(song, 6000);
    CHECK(run.sequencer.position() == placeInSong(song, 0, 2));
}

TEST_CASE("T3: carrying on from a step that is now after the break starts that pattern again" * doctest::should_fail())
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

TEST_CASE("T5: letting go of a key does not cut off a note that the song has started since" * doctest::should_fail())
{
    Song song = makeNewSong();
    song.patterns[0].at({0, 1}) = Note{};
    const PlayableSong playable(std::make_shared<const Song>(song));
    SongPlayer player(48000);
    std::vector<float> left(6000);
    std::vector<float> right(6000);
    const auto loudestOfNextStep = [&] {
        player.render(playable, {left, right});
        return std::ranges::max(left);
    };
    player.play(startOfSong(song));
    player.sound(0, Note{.pitch = Pitch{72}});
    loudestOfNextStep();
    loudestOfNextStep(); // The song's own note starts here.
    player.letGo(0);
    loudestOfNextStep();
    CHECK(loudestOfNextStep() > 0.01f);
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
