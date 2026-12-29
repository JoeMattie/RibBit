// What was not heard before the song turns round is worked out, and sounds as if it had been heard.

#include "synth/engine/SoundAhead.h"
#include "synth/engine/tests/BackwardsRig.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <optional>
#include <thread>

using namespace iconsequence;
using namespace iconsequence::backwards;

namespace {

constexpr int bar = stepCount * step;

int workOutAll(LiveEngine& engine)
{
    int columns = 0;
    while (engine.workOutSound())
        ++columns;
    return columns;
}

} // namespace

TEST_CASE("a column that was not heard sounds as if it had been played with the one before it")
{
    Song song = songWithNotes(5);
    SUBCASE("as it is") {}
    SUBCASE("with a shuffle") { song.shuffle = Shuffle{100}; }
    SUBCASE("with echoes and maximizers")
    {
        song.effects[0] = Delay{};
        song.tracks[1].sends.fill(Volume{40});
        song.masterEffects[0] = Maximizer{.loudness = MaximizerLoudness{0}};
    }
    SUBCASE("with echoes and a maximizer in a group")
    {
        song.trackGroups[0].effects[0] = Delay{};
        song.trackGroups[0].effects[1] = Maximizer{};
    }
    SUBCASE("with automation in an earlier column")
    {
        for (const int at : {0, 5, 10, 15})
            song.patterns[0].automation[{at % 4, at}].changes = {{"master.volume", 40.0 + at}};
    }
    SUBCASE("with a pattern break in the column before")
    {
        song.patterns[1].at({0, 20}) = PatternBreak{};
    }
    Rig truth(song, std::nullopt);
    truth.engine.play({1, 0});
    const int end = playedStepCount(song, song.order[1]) * step + bar;
    truth.hear(end + step);

    Rig rig(song);
    rig.engine.play({3, 0});
    const int turn = 10 * step;
    rig.hear(turn);
    rig.engine.prepareSoundBackwards(true);
    REQUIRE(workOutAll(rig.engine) >= 2);
    rig.engine.playSoundBackwards();
    rig.hear(turn + 30 * step);
    REQUIRE(rig.loudest(2 * turn + fade, 2 * turn + 29 * step) > 0.05f);
    CHECK(isMirrored(rig, 2 * turn, truth, end, 29 * step, fade));
}

TEST_CASE("where the kept sound ends, the worked-out one goes on without a gap, also just beside the edge of a step")
{
    constexpr int turn = 2 * bar + 20 * step;
    for (const int framesKept : {10 * step, 10 * step + 100, 10 * step + step / 2}) {
        CAPTURE(framesKept);
        Rig rig(songWithNotes(3), framesKept);
        rig.engine.play({0, 0});
        rig.hear(turn);
        rig.engine.playSoundBackwards();
        REQUIRE(workOutAll(rig.engine) >= 1);
        rig.hear(15 * step);
        float largest = 0;
        for (int frame = 0; frame < 14 * step; ++frame)
            largest = std::max(largest, std::abs(rig.at(turn + frame) - rig.at(turn - 1 - frame)));
        CHECK(largest < 0.0001f);
    }
}

TEST_CASE("at the highest tempo and the largest shuffle, a worked-out column still has all of its steps")
{
    Song song = songWithNotes(3);
    song.tempo = Tempo{Tempo::highest};
    song.shuffle = Shuffle{100};
    Rig rig(song);
    rig.engine.playSoundBackwards();
    rig.engine.play({1, stepCount - 1});
    rig.hear(480);
    REQUIRE(workOutAll(rig.engine) > 0);
    constexpr int stepNow = 2571;
    rig.hear(70 * stepNow);
    for (int from = 2 * stepNow; from < 60 * stepNow; from += 4 * stepNow)
        CHECK(rig.loudest(from, from + 4 * stepNow) > 0.01f);
}

TEST_CASE("Play begins with the kept sound as soon as its column is worked out")
{
    const Song song = songWithNotes(3);
    Rig rig(song), truth(song, std::nullopt);
    rig.engine.playSoundBackwards();
    rig.engine.play({1, 12});
    rig.hear(1000);
    CHECK(rig.loudest(0, 900) == 0);
    REQUIRE(workOutAll(rig.engine) > 0);
    rig.hear(17 * step);
    truth.engine.play({0, 0});
    truth.hear(2 * bar);
    REQUIRE(rig.loudest(1000 + fade, 12 * step) > 0.05f);
    CHECK(isMirrored(rig, 0, truth, bar + 13 * step, 13 * step, 1000 + fade));
    CHECK(isMirrored(rig, 13 * step, truth, bar, 4 * step, fade));
}

TEST_CASE("a loop is worked out once, and then goes round")
{
    Rig rig(songWithNotes(3));
    rig.engine.setOptions({.loopPattern = true});
    rig.engine.playSoundBackwards();
    rig.engine.play({1, 3});
    rig.hear(480);
    CHECK(workOutAll(rig.engine) == 2); // Up to the fourth step first, and then the whole one.
    for (int round = 0; round < 3; ++round) {
        rig.hear(bar);
        CHECK(workOutAll(rig.engine) == 0);
    }
    CHECK(rig.engine.playhead().position.place == 1);
    for (int from = 5 * step; from < 3 * bar - 4 * step; from += 4 * step)
        CHECK(rig.loudest(from, from + 4 * step) > 0.02f);
}

TEST_CASE("after a change of the song, the old sound goes on until the new one is worked out")
{
    Song song = songWithNotes(4);
    Rig rig(song);
    rig.engine.play({0, 0});
    rig.hear(2 * bar);
    rig.engine.playSoundBackwards();
    rig.hear(4 * step);
    for (TrackSettings& track : song.tracks)
        track.mute = true;
    rig.send(song);
    const int change = 2 * bar + 4 * step;
    rig.hear(4 * step);
    CHECK(isMirrored(rig, 2 * bar, 2 * bar, 7 * step));
    REQUIRE(workOutAll(rig.engine) > 0);
    rig.hear(4 * step);
    CHECK(rig.loudest(change, change + 3 * step) > 0.05f);
    CHECK(rig.loudest(change + 4 * step + fade, change + 7 * step) == 0);

    for (TrackSettings& track : song.tracks)
        track.mute = false;
    rig.send(song);
    rig.hear(480);
    REQUIRE(workOutAll(rig.engine) > 0);
    rig.hear(4 * step);
    CHECK(rig.loudest(change + 9 * step, change + 11 * step) > 0.05f);
}

TEST_CASE("a name or a text changes nothing of the sound, and everything else does")
{
    const Song song = songWithNotes(2);
    const auto differs = [&](auto change) {
        Song other = song;
        change(other);
        return !soundTheSame(song, other);
    };
    CHECK_FALSE(differs([](Song&) {}));
    CHECK_FALSE(differs([](Song& other) { other.name = "Another"; }));
    CHECK_FALSE(differs([](Song& other) { other.comment = "Another"; }));
    CHECK(differs([](Song& other) { other.tempo = Tempo{121}; }));
    CHECK(differs([](Song& other) { other.shuffle = Shuffle{1}; }));
    CHECK(differs([](Song& other) { other.tracks[3].solo = true; }));
    CHECK(differs([](Song& other) { other.trackGroups[1].volume = Volume{99}; }));
    CHECK(differs([](Song& other) { other.effects[0] = Maximizer{}; }));
    CHECK(differs([](Song& other) { other.trackGroups[1].effects[0] = Delay{}; }));
    CHECK(differs([](Song& other) { other.masterEffects[0] = Maximizer{}; }));
    CHECK(differs([](Song& other) { other.masterVolume = Volume{99}; }));
    CHECK(differs([](Song& other) { other.instruments[0].controls["waveform"] = std::string("saw"); }));
    CHECK(differs([](Song& other) { other.patterns[1].at({0, 3}) = Note{}; }));
    CHECK(differs([](Song& other) { std::swap(other.order[0], other.order[1]); }));
    CHECK(differs([](Song& other) { other.trackLock = true; }));
}

TEST_CASE("nothing is worked out while nobody needs it")
{
    Rig rig(songWithNotes(3));
    rig.engine.play({1, 0});
    rig.hear(4 * step);
    CHECK_FALSE(rig.engine.workOutSound());
    rig.engine.setDirection(PlayDirection::backwards);
    rig.hear(step);
    CHECK_FALSE(rig.engine.workOutSound());
    rig.engine.prepareSoundBackwards(true);
    CHECK(rig.engine.workOutSound());
    rig.engine.prepareSoundBackwards(false);
    CHECK_FALSE(rig.engine.workOutSound());
    rig.engine.playSoundBackwards();
    CHECK(rig.engine.workOutSound());
    rig.engine.setDirection(PlayDirection::forwards);
    CHECK_FALSE(rig.engine.workOutSound());

    Rig without(songWithNotes(3), std::nullopt);
    without.engine.playSoundBackwards();
    without.engine.play({1, 0});
    without.hear(step);
    CHECK_FALSE(without.engine.workOutSound());
}

TEST_CASE("a song that was there before the first sound was kept is worked out too")
{
    LiveEngine engine;
    engine.setSong(std::make_shared<const Song>(songWithNotes(3)));
    engine.setOptions({.loopPattern = true});
    engine.keepSound(room);
    engine.prepare(48000, 480);
    engine.playSoundBackwards();
    engine.play({1, 5});
    std::array<float, 480> left{}, right{};
    engine.process(left.data(), right.data(), 480);
    CHECK(workOutAll(engine) == 2);
}

TEST_CASE("the sound thread allocates and frees nothing, and does not wait, while another thread works out")
{
    Song song = songWithNotes(6);
    Rig rig(song);
    std::atomic<bool> isOver{false};
    std::atomic<int> worked{0};
    std::thread worker([&] {
        while (!isOver.load())
            if (rig.engine.workOutSound())
                worked.fetch_add(1);
            else
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
    });
    std::atomic<std::size_t> allocated{0}, freed{0};
    std::thread sound([&] {
        std::array<float, 480> left{}, right{};
        const std::size_t allocatedBefore = allocationsOnThisThread(), freedBefore = releasesOnThisThread();
        while (!isOver.load()) {
            rig.engine.process(left.data(), right.data(), 480);
            allocated.store(allocationsOnThisThread() - allocatedBefore);
            freed.store(releasesOnThisThread() - freedBefore);
            std::this_thread::sleep_for(std::chrono::microseconds(200));
        }
    });
    rig.engine.play({3, 0});
    for (int turn = 0; turn < 30; ++turn) {
        if (turn % 5 == 4)
            rig.engine.setDirection(PlayDirection::forwards);
        else
            rig.engine.playSoundBackwards();
        if (turn % 3 == 0) {
            song.tempo = Tempo{100 + turn * 3};
            rig.send(song);
        }
        if (turn % 7 == 0)
            rig.engine.jumpTo({turn % 6, 5});
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }
    isOver.store(true);
    worker.join();
    sound.join();
    CHECK(worked.load() > 0);
    CHECK(allocated.load() == 0);
    CHECK(freed.load() == 0);
}
