#include "synth/engine/tests/GainsInSongRig.h"
#include "synth/mix/tests/ThroughTracks.h"

using namespace iconsequence;
using namespace iconsequence::test;
using throughtracks::loudest;

TEST_CASE("Tiny speaker stops at rest and repeats the same noise on Play")
{
    Playing playing(notesThrough(TinySpeaker{.noise{100}}));
    playing.play();
    const Sound first = playing.record(2 * step);
    playing.record(1234);
    playing.player.stop();
    const auto tail = playing.record(4 * step);
    CHECK(loudest(std::span(tail).last(step)) == 0);
    REQUIRE(playing.player.isSilent());
    CHECK(playing.player.isAtRest());
    playing.play();
    CHECK(playing.record(2 * step) == first);
}

TEST_CASE("Tiny speaker bypass and zero row Mix preserve every sample")
{
    Song song = notesThrough(NoEffect{});
    const Sound original = soundOf(song, step);
    song.effects[1] = TinySpeaker{.noise{100}, .isOn = false};
    song.trackGroups[0].effects[0] = TinySpeaker{.mix{0}};
    song.masterEffects[1] = TinySpeaker{.mix{0}};
    CHECK(soundOf(song, step) == original);
    song.masterEffects[1] = TinySpeaker{.mix{50}};
    const Sound half = soundOf(song, step);
    CHECK(half != original);
    song.masterEffects[1] = TinySpeaker{};
    CHECK(soundOf(song, step) != half);
}
