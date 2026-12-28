// One song plays in the background, and Play in the other one takes over from it, on the beat.

#include "core/playback/Timing.h"
#include "synth/engine/tests/TwoSongsRig.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <cmath>
#include <cstddef>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::twosongs;

namespace {

/// The first sample of a step in the first column, when step 1 begins with sample 0.
int startOfStep(int step, const Song& song)
{
    const auto ticks = static_cast<double>(stepStartTick(step, song.shuffle));
    return static_cast<int>(std::lround(exactFrame(ticks, song.tempo, sampleRate)));
}

/// The first step that is still to come after so many frames.
int stepAfter(int frames, const Song& song)
{
    int step = 0;
    while (startOfStep(step, song) < frames)
        ++step;
    return step;
}

/// Two songs in one engine: the first one plays, and the second one is in view.
struct TakeoverRig : Rig {
    TakeoverRig(const Song& a, const Song& b) : Rig(a)
    {
        engine.play({0, 0});
        openSecond(b);
    }

    Playhead a() const { return engine.playheadInBackground(); }
    Playhead b() const { return engine.playhead(); }
};

/// What is heard when only this song is there, plays from one sample on and is stopped at another one.
struct Alone : Rig {
    using Rig::Rig;

    void playAt(int frame, const PlayPosition& from)
    {
        hearUntil(frame);
        engine.play(from);
    }
    void stopAt(int frame)
    {
        hearUntil(frame);
        engine.stop();
    }
    void hearUntil(int frame) { sound.hearFrames(engine, frame - static_cast<int>(sound.left.size())); }
};

/// The samples with which its next steps begin.
std::vector<int> stepsHeard(LiveEngine& engine)
{
    std::vector<int> frames;
    while (const auto crossing = engine.nextStepCrossing())
        frames.push_back(static_cast<int>(std::lround(crossing->start * sampleRate)));
    return frames;
}

Song withBreak(Song song, int step)
{
    slotIn(song, 0, {0, step}) = PatternBreak{};
    return song;
}

/// Presses Play in the second song after so many frames of the first, and compares every sample.
void checkTakeover(const Song& a, const Song& b, int framesBefore, int framesInBlock = blockFrames)
{
    CAPTURE(framesBefore);
    CAPTURE(framesInBlock);
    const int step = stepAfter(framesBefore, a);
    const int begins = startOfStep(step, a);
    const int all = begins + 15000;

    TakeoverRig both(a, b);
    both.sound.hearFrames(both.engine, framesBefore, framesInBlock);
    both.engine.play({0, 17}); // The step does not count.
    both.sound.hearFrames(both.engine, all - framesBefore, framesInBlock);

    Alone first(a), second(b);
    first.playAt(0, {0, 0});
    first.stopAt(begins);
    first.hearUntil(all);
    second.playAt(begins, {0, step});
    second.hearUntil(all);
    REQUIRE(first.sound.loudest() > 0.001f);
    REQUIRE(second.sound.loudest() > 0.001f);
    CHECK(both.sound == sumOf(first.sound, second.sound));
}

} // namespace

TEST_CASE("the second song comes in with the first sample after the step that plays, at any tempo and shuffle")
{
    Song a = songWithNotes(40), b = songWithNotes(60);
    b.tempo = Tempo{97};
    for (const int tempo : {40, 133, 280}) {
        for (const int shuffle : {0, 37, 100}) {
            CAPTURE(tempo);
            CAPTURE(shuffle);
            a.tempo = Tempo{tempo};
            a.shuffle = b.shuffle = Shuffle{shuffle};
            for (const int framesInBlock : {64, 480, 4099})
                checkTakeover(a, b, 7000 + framesInBlock, framesInBlock);
        }
    }
}

TEST_CASE("a press that comes one sample too late brings the second song one step later")
{
    const Song a = songWithNotes(40), b = songWithNotes(60);
    REQUIRE(startOfStep(2, a) == 12000);
    CHECK(stepAfter(11999, a) == 2);
    CHECK(stepAfter(12000, a) == 2);
    CHECK(stepAfter(12001, a) == 3);
    for (const int framesBefore : {11999, 12000, 12001})
        checkTakeover(a, b, framesBefore);
}

TEST_CASE("no beat of the first song moves when the second one has another shuffle or tempo")
{
    // At 120 beats a minute a step is 6000 samples, and each percent of shuffle is 30.
    Song a = songWithNotes(40), b = songWithNotes(60);
    a.shuffle = Shuffle{60};
    b.shuffle = Shuffle{20};
    const auto play = [&](int framesBefore) {
        TakeoverRig rig(a, b);
        rig.sound.hearFrames(rig.engine, framesBefore);
        rig.engine.play({0, 0});
        rig.sound.hearFrames(rig.engine, 40000 - framesBefore);
        return stepsHeard(rig.engine);
    };
    CHECK(play(13000) == std::vector{19800, 24000, 30600, 36000}); // From step 4 on, which is a late one.
    CHECK(play(10000) == std::vector{12000, 18600, 24000, 30600, 36000});
    b.tempo = Tempo{60};
    CHECK(play(13000) == std::vector{19800, 28200}); // The rest of the step at the new tempo.
}

TEST_CASE("both songs count the samples alike over a takeover, so the line can go on")
{
    const Song a = songWithNotes(40), b = songWithNotes(60);
    TakeoverRig rig(a, b);
    rig.sound.hearFrames(rig.engine, 13000);
    rig.engine.play({0, 0});
    rig.sound.hearFrames(rig.engine, 13000);
    CHECK(stepsHeard(rig.engine) == std::vector{18000, 24000});
    rig.engine.changeSongs();
    CHECK(stepsHeard(rig.engine) == std::vector{0, 6000, 12000});
}

TEST_CASE("the second song waits for the step to end, and then the first one stops")
{
    TakeoverRig rig(songWithNotes(40), songWithNotes(60));
    rig.sound.hearFrames(rig.engine, 13000);
    rig.engine.play({0, 0});
    rig.sound.hearFrames(rig.engine, 5000);
    CHECK(rig.engine.settled());
    CHECK(rig.b().isTakingOver);
    CHECK(rig.b().state == PlayState::stopped);
    CHECK(rig.a().state == PlayState::playing);
    rig.sound.hearFrames(rig.engine, 1);
    CHECK_FALSE(rig.b().isTakingOver);
    CHECK(rig.b().state == PlayState::playing);
    CHECK(rig.b().position == PlayPosition{0, 3});
    CHECK(rig.a().state == PlayState::stopped);
    CHECK(rig.a().position == PlayPosition{0, 2});
}

TEST_CASE("the second song comes in with step 1 when the step is not there")
{
    const Song a = songWithNotes(40), b = songWithNotes(60);
    const auto play = [](const Song& first, const Song& second, int framesBefore) {
        TakeoverRig rig(first, second);
        rig.sound.hearFrames(rig.engine, framesBefore);
        rig.engine.play({1, 12});
        rig.sound.hearFrames(rig.engine, 6000);
        CHECK(rig.a().state == PlayState::stopped);
        REQUIRE(rig.b().state == PlayState::playing);
        CHECK(rig.b().position.place == 1);
        return rig.b().position.step;
    };
    Song withEnd = b;
    slotIn(withEnd, 1, {0, 5}) = PatternBreak{};
    CHECK(play(a, withEnd, 4 * 6000 - 100) == 4);
    CHECK(play(a, withEnd, 5 * 6000 - 100) == 0); // On the END.
    CHECK(play(a, withEnd, 9 * 6000 - 100) == 0);
    CHECK(play(withBreak(a, 8), b, 7 * 6000 - 100) == 7);
    CHECK(play(withBreak(a, 8), b, 8 * 6000 - 100) == 0); // The first song has come to its own END.
    CHECK(play(a, b, stepCount * 6000 - 100) == 0);
}

TEST_CASE("the second song comes in also when the first one would end just there")
{
    Song a = songWithNotes(40);
    a.order.resize(1);
    Rig rig(a);
    rig.engine.setOptions({.repeatSong = false});
    rig.engine.play({0, stepCount - 1});
    rig.openSecond(songWithNotes(60));
    rig.sound.hearFrames(rig.engine, 5000);
    rig.engine.play({0, 9});
    rig.sound.hearFrames(rig.engine, 1001);
    CHECK(rig.engine.playhead().state == PlayState::playing);
    CHECK(rig.engine.playhead().position == PlayPosition{0, 0});
    CHECK(rig.engine.playheadInBackground().state == PlayState::stopped);
}

TEST_CASE("Stop before the step has ended takes the Play back, and nothing in the first song has changed")
{
    const Song a = songWithNotes(40);
    TakeoverRig rig(a, songWithNotes(60));
    rig.sound.hearFrames(rig.engine, 13000);
    rig.engine.play({0, 0});
    rig.sound.hearFrames(rig.engine, 2000);
    REQUIRE(rig.b().isTakingOver);
    rig.engine.stop();
    rig.sound.hearFrames(rig.engine, 25000);
    CHECK_FALSE(rig.b().isTakingOver);
    CHECK(rig.b().state == PlayState::stopped);

    Alone alone(a);
    alone.playAt(0, {0, 0});
    alone.hearUntil(40000);
    CHECK(rig.sound == alone.sound);
}

TEST_CASE("whoever goes back and presses Play or Stop there takes back the Play that waits")
{
    for (const bool stops : {true, false}) {
        CAPTURE(stops);
        TakeoverRig rig(songWithNotes(40), songWithNotes(60));
        rig.sound.hearFrames(rig.engine, 13000);
        rig.engine.play({0, 0});
        rig.sound.hearFrames(rig.engine, 2000);
        rig.engine.changeSongs();
        if (stops)
            rig.engine.stop();
        else
            rig.engine.play({0, 20});
        rig.sound.hearFrames(rig.engine, 10000);
        CHECK(rig.engine.playhead().state == (stops ? PlayState::stopped : PlayState::playing));
        CHECK(rig.engine.playhead().position == PlayPosition{0, stops ? 2 : 21});
        CHECK(rig.engine.playheadInBackground().state == PlayState::stopped);
        CHECK_FALSE(rig.engine.playheadInBackground().isTakingOver);
    }
}

TEST_CASE("a song can be stopped while the other one is in view")
{
    const Song a = songWithNotes(40), b = songWithNotes(60);
    constexpr int before = 8000, after = 20000;
    SUBCASE("it plays")
    {
        TakeoverRig both(a, b);
        both.sound.hearFrames(both.engine, before);
        CHECK(both.engine.stopInBackground());
        both.sound.hearFrames(both.engine, after);
        CHECK(both.a().state == PlayState::stopped);
        Alone first(a);
        first.playAt(0, {0, 0});
        first.stopAt(before);
        first.hearUntil(before + after);
        CHECK(both.sound == first.sound);
    }
    SUBCASE("its Play waits for the step of the other one to end")
    {
        TakeoverRig both(a, b);
        both.sound.hearFrames(both.engine, before);
        both.engine.play({0, 0});
        both.engine.changeSongs();
        CHECK(both.engine.stopInBackground());
        both.sound.hearFrames(both.engine, after);
        CHECK(both.engine.playhead().state == PlayState::playing);
        CHECK(both.engine.playheadInBackground().state == PlayState::stopped);
    }
    SUBCASE("there is only one")
    {
        Rig one(a);
        one.engine.play({0, 0});
        CHECK(one.engine.stopInBackground());
        one.sound.hearFrames(one.engine, before);
        CHECK(one.engine.playhead().state == PlayState::playing);
    }
}

TEST_CASE("the first song goes on as if nothing had happened when the second one cannot play")
{
    const Song a = songWithNotes(40);
    Alone alone(a);
    alone.playAt(0, {0, 0});
    alone.hearUntil(40000);

    Song b = songWithNotes(60);
    b.order.resize(1);
    SUBCASE("because every pattern begins with an END")
    {
        TakeoverRig rig(a, withBreak(b, 0));
        rig.sound.hearFrames(rig.engine, 13000);
        rig.engine.play({0, 0});
        rig.sound.hearFrames(rig.engine, 27000);
        CHECK(rig.b().state == PlayState::nothingToPlay);
        CHECK(rig.a().state == PlayState::playing);
        CHECK(rig.sound == alone.sound);
    }
    SUBCASE("because the column was deleted while the Play waited")
    {
        TakeoverRig rig(a, b);
        rig.sound.hearFrames(rig.engine, 13000);
        rig.engine.play({0, 0});
        rig.sound.hearFrames(rig.engine, 2000);
        CHECK_FALSE(rig.engine.takeRefusedJump());
        b.order.clear();
        b.order.push_back(Column::with(b.patterns[0].id));
        rig.engine.setSong(shared(b));
        rig.sound.hearFrames(rig.engine, 25000);
        CHECK(rig.engine.takeRefusedJump());
        CHECK(rig.b().state == PlayState::stopped);
        CHECK(rig.a().state == PlayState::playing);
        CHECK(rig.sound == alone.sound);
    }
}

TEST_CASE("an empty song takes over too, and only what still rings of the first one is heard")
{
    const Song a = songWithNotes(40);
    TakeoverRig rig(a, makeNewSong());
    rig.sound.hearFrames(rig.engine, 13000);
    rig.engine.play({0, 0});
    rig.sound.hearFrames(rig.engine, 27000);
    CHECK(rig.b().state == PlayState::playing);
    Alone alone(a);
    alone.playAt(0, {0, 0});
    alone.stopAt(18000);
    alone.hearUntil(40000);
    CHECK(rig.sound == alone.sound);
}

TEST_CASE("a Play begins at once where it was told when the first song has been stopped before it")
{
    // Both come in one block, as after a time without a sound device.
    TakeoverRig rig(songWithNotes(40), songWithNotes(60));
    rig.sound.hearFrames(rig.engine, 13000);
    rig.engine.changeSongs();
    rig.engine.stop();
    rig.engine.changeSongs();
    rig.engine.play({1, 5});
    rig.sound.hearFrames(rig.engine, 1);
    CHECK(rig.b().state == PlayState::playing);
    CHECK(rig.b().position == PlayPosition{1, 5});
    CHECK(rig.a().state == PlayState::stopped);
}

TEST_CASE("of two songs that are started before there is any sound, only the later one goes on")
{
    for (const bool secondIsLater : {true, false}) {
        CAPTURE(secondIsLater);
        Rig rig(songWithNotes(40));
        rig.openSecond(songWithNotes(60));
        if (secondIsLater)
            rig.engine.changeSongs();
        rig.engine.play({0, 0});
        rig.engine.changeSongs();
        rig.engine.play({0, 0});
        rig.sound.hearFrames(rig.engine, 6001);
        CHECK(rig.engine.playhead().state == PlayState::playing);
        CHECK(rig.engine.playheadInBackground().state != PlayState::playing);
    }
}

TEST_CASE("presses that come all at once count in their order, whichever of the two songs the engine looks at first")
{
    // The song in view is the first one of the engine, or the second one.
    const auto inBothRoles = [](const auto& check) {
        for (const bool isFirst : {true, false}) {
            CAPTURE(isFirst);
            Rig rig(songWithNotes(40));
            rig.openSecond(songWithNotes(60));
            if (isFirst)
                rig.engine.changeSongs();
            check(rig);
        }
    };
    SUBCASE("Play in one song, Play in the other one and Stop there")
    {
        inBothRoles([](Rig& rig) {
            rig.engine.play({0, 4});
            rig.engine.changeSongs();
            rig.engine.play({0, 0});
            rig.engine.stop();
            rig.sound.hearFrames(rig.engine, 100);
            CHECK(rig.engine.playheadInBackground().state == PlayState::playing);
            CHECK(rig.engine.playheadInBackground().position == PlayPosition{0, 4});
            CHECK(rig.engine.playhead().state == PlayState::stopped);
        });
    }
    SUBCASE("Play from another step in the song that plays, and Play in the other one")
    {
        inBothRoles([](Rig& rig) {
            rig.engine.play({0, 0});
            rig.sound.hearFrames(rig.engine, 13000);
            rig.engine.play({0, 20});
            rig.engine.changeSongs();
            rig.engine.play({0, 0});
            rig.sound.hearFrames(rig.engine, 100);
            CHECK(rig.engine.playheadInBackground().position == PlayPosition{0, 20});
            CHECK(rig.engine.playhead().isTakingOver);
            rig.sound.hearFrames(rig.engine, 6000);
            CHECK(rig.engine.playheadInBackground().state == PlayState::stopped);
            CHECK(rig.engine.playhead().state == PlayState::playing);
            CHECK(rig.engine.playhead().position == PlayPosition{0, 21});
        });
    }
    SUBCASE("Play in one song, and Stop in the other one, which plays")
    {
        inBothRoles([](Rig& rig) {
            rig.engine.play({0, 0});
            rig.sound.hearFrames(rig.engine, 13000);
            rig.engine.changeSongs();
            rig.engine.play({0, 0});
            rig.engine.changeSongs();
            rig.engine.stop();
            rig.sound.hearFrames(rig.engine, 10000);
            CHECK(rig.engine.playhead().state == PlayState::stopped);
            CHECK(rig.engine.playheadInBackground().state == PlayState::stopped);
        });
    }
}

TEST_CASE("a Stop for both songs works as long as one of them has room for it, whichever of them plays or waits")
{
    for (const bool isOver : {false, true}) {
        for (const bool isFirstFull : {false, true}) {
            CAPTURE(isOver);
            CAPTURE(isFirstFull);
            TakeoverRig rig(songWithNotes(40), songWithNotes(60));
            rig.sound.hearFrames(rig.engine, 13000);
            rig.engine.play({0, 0});
            rig.sound.hearFrames(rig.engine, isOver ? 6000 : 100);
            REQUIRE((rig.b().state == PlayState::playing) == isOver);
            const auto fillQueue = [&] {
                while (rig.engine.keyUp(0))
                    ;
            };
            if (isFirstFull)
                rig.engine.changeSongs();
            fillQueue();
            if (isFirstFull)
                rig.engine.changeSongs();
            CHECK(rig.engine.stopBoth());

            std::vector<float> left(blockFrames), right(blockFrames);
            const auto before = allocationsOnThisThread();
            rig.engine.process(left.data(), right.data(), blockFrames);
            CHECK(allocationsOnThisThread() == before);
            rig.sound.hearFrames(rig.engine, 10000);
            CHECK(rig.a().state == PlayState::stopped);
            CHECK(rig.b().state == PlayState::stopped);
            CHECK_FALSE(rig.b().isTakingOver);

            fillQueue();
            rig.engine.changeSongs();
            fillQueue();
            CHECK_FALSE(rig.engine.stopBoth());
        }
    }
}

TEST_CASE("a Stop for only one song leaves a Play that waits in the other one, and that one starts at once")
{
    for (const bool atOnce : {false, true}) {
        CAPTURE(atOnce);
        TakeoverRig rig(songWithNotes(40), songWithNotes(60));
        rig.sound.hearFrames(rig.engine, 13000);
        rig.engine.play({1, 7});
        if (!atOnce)
            rig.sound.hearFrames(rig.engine, 100);
        rig.engine.changeSongs();
        CHECK(rig.engine.stopOnlyThis());
        rig.engine.changeSongs();
        rig.sound.hearFrames(rig.engine, 100);
        CHECK(rig.a().state == PlayState::stopped);
        CHECK(rig.b().state == PlayState::playing);
        CHECK(rig.b().position == PlayPosition{1, 7});
    }
}

TEST_CASE("after a jump that waits, the second song comes in with the step to which the first one was going")
{
    Song a = songWithNotes(40);
    a.patterns.push_back({.id = patternWithNumber(rowCount)});
    a.order[1] = Column::with(patternWithNumber(rowCount));
    slotIn(a, 1, {0, 3}) = PatternBreak{}; // So that the step after the one that plays is not in this column.
    const Song b = songWithNotes(60);
    const auto stepAfterJump = [&](const auto& jump) {
        TakeoverRig rig(a, b);
        rig.sound.hearFrames(rig.engine, 13000);
        rig.engine.changeSongs();
        jump(rig.engine);
        rig.engine.changeSongs();
        rig.engine.play({1, 0});
        rig.sound.hearFrames(rig.engine, 5001);
        CHECK(rig.a().state == PlayState::stopped);
        REQUIRE(rig.b().state == PlayState::playing);
        CHECK(rig.b().position.place == 1);
        return rig.b().position.step;
    };
    CHECK(stepAfterJump([](LiveEngine& engine) { engine.jumpTo({0, 20}); }) == 20);
    CHECK(stepAfterJump([](LiveEngine& engine) { engine.jumpToPlace(1); }) == 0);
}

TEST_CASE("a jump that comes just when the second song takes over still counts for it")
{
    TakeoverRig rig(songWithNotes(40), songWithNotes(60));
    rig.sound.hearFrames(rig.engine, 13000);
    rig.engine.play({1, 0});
    rig.sound.hearFrames(rig.engine, 5000);
    REQUIRE(rig.a().state == PlayState::playing);
    rig.engine.changeSongs();
    rig.engine.jumpTo({0, 20});
    rig.engine.changeSongs();
    rig.sound.hearFrames(rig.engine, 1);
    CHECK(rig.a().state == PlayState::stopped);
    CHECK(rig.b().state == PlayState::playing);
    CHECK(rig.b().position == PlayPosition{1, 20});
}

TEST_CASE("the first song can take over again while its echoes still ring")
{
    const Song a = songWithNotes(40), b = songWithNotes(60);
    TakeoverRig both(a, b);
    both.sound.hearFrames(both.engine, 13000);
    both.engine.play({0, 0}); // From 18000 on.
    both.sound.hearFrames(both.engine, 15000);
    both.engine.changeSongs();
    both.engine.play({0, 0}); // From 30000 on, with step 6.
    both.sound.hearFrames(both.engine, 22000);

    Alone first(a), second(b);
    first.playAt(0, {0, 0});
    first.stopAt(18000);
    first.playAt(30000, {0, 5});
    first.hearUntil(50000);
    second.playAt(18000, {0, 3});
    second.stopAt(30000);
    second.hearUntil(50000);
    CHECK(both.sound == sumOf(first.sound, second.sound));
}

TEST_CASE("another song can be opened in place of the first one while its echoes still ring")
{
    const Song a = songWithNotes(40), b = songWithNotes(60), other = songWithNotes(50);
    TakeoverRig both(a, b);
    both.sound.hearFrames(both.engine, 13000);
    both.engine.play({0, 0});
    both.sound.hearFrames(both.engine, 9000);
    both.engine.changeSongs();
    both.engine.stop();
    both.engine.setSong(shared(other));
    both.engine.keyDown(2, Note{});
    both.sound.hearFrames(both.engine, 28000);
    CHECK(both.engine.playheadInBackground().state == PlayState::playing);

    Alone first(a), second(b);
    first.playAt(0, {0, 0});
    first.stopAt(18000);
    first.stopAt(22000);
    first.engine.setSong(shared(other));
    first.engine.keyDown(2, Note{});
    first.hearUntil(50000);
    second.playAt(18000, {0, 3});
    second.hearUntil(50000);
    CHECK(both.sound == sumOf(first.sound, second.sound));
}

TEST_CASE("a tap in the second song sounds on until that song comes in")
{
    const Song a = songWithNotes(40), b = songWithNotes(60);
    TakeoverRig both(a, b);
    both.sound.hearFrames(both.engine, 13000);
    both.engine.play({0, 0});
    both.engine.keyDown(4, Note{});
    both.sound.hearFrames(both.engine, 27000);

    Alone first(a), second(b);
    first.playAt(0, {0, 0});
    first.stopAt(18000);
    first.hearUntil(40000);
    second.hearUntil(13000);
    second.engine.keyDown(4, Note{});
    second.playAt(18000, {0, 3});
    second.hearUntil(40000);
    CHECK(both.sound == sumOf(first.sound, second.sound));
}

TEST_CASE("a takeover that waits still comes after a change of sample rate")
{
    TakeoverRig rig(songWithNotes(40), songWithNotes(60));
    rig.sound.hearFrames(rig.engine, 13000);
    rig.engine.play({0, 0});
    rig.sound.hearFrames(rig.engine, 1000);
    rig.engine.prepare(96000, blockFrames);
    rig.sound.hearFrames(rig.engine, 11999);
    CHECK(rig.b().isTakingOver);
    rig.sound.hearFrames(rig.engine, 2);
    CHECK(rig.b().state == PlayState::playing);
    CHECK(rig.b().position == PlayPosition{0, 3});
    CHECK(rig.a().state == PlayState::stopped);
}

TEST_CASE("the metronome and half speed go on over a takeover")
{
    Song a = makeNewSong(), b = makeNewSong();
    TakeoverRig rig(a, b);
    rig.engine.setMetronome(true);
    rig.engine.setHalfSpeed(true);
    rig.sound.hearFrames(rig.engine, 37000); // In step 4, which ends at 48000.
    rig.engine.play({0, 0});
    rig.sound = {};
    rig.sound.hearFrames(rig.engine, 11000);
    CHECK(rig.sound.loudest() == 0);
    rig.sound.hearFrames(rig.engine, 1000);
    CHECK(rig.b().position == PlayPosition{0, 4});
    CHECK(rig.sound.loudest() > 0.1f);
}
