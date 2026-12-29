// The kept sound, and the notes that take over from it.

#include "synth/engine/KeptSound.h"
#include "synth/engine/LiveEngine.h"
#include "tests/support/AllocationCount.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace iconsequence;

namespace {

constexpr int step = 6000; // At 120 BPM and 48 kHz.
constexpr int fade = 1300; // After it, only one of the two sounds of a change is left.
constexpr std::size_t room = 20 * 48000;

Song songWithNotes(int columns)
{
    Song song = makeNewSong();
    song.patterns.clear();
    song.order.clear();
    for (int column = 0; column < columns; ++column) {
        Pattern pattern{.id = patternWithNumber(column)};
        for (int at = column % 3; at < stepCount; at += 2 + column % 3)
            pattern.at({at % 4, at}) = Note{.pitch = Pitch{40 + (at * 7 + column * 5) % 20}, .velocity = Velocity{60}};
        song.patterns.push_back(pattern);
        song.order.push_back(Column::with(pattern.id));
    }
    for (Instrument& instrument : song.instruments)
        instrument.controls["waveform"] = std::string("sine"); // Any jump of the sound is easy to see then.
    return song;
}

struct Rig {
    explicit Rig(const Song& song, std::optional<std::size_t> framesKept = room)
    {
        if (framesKept)
            engine.keepSound(*framesKept);
        engine.prepare(48000, 480);
        send(song);
    }

    void send(const Song& song) { engine.setSong(std::make_shared<const Song>(song)); }

    void hear(int frames, int framesInBlock = 480)
    {
        for (int done = 0; done < frames; done += framesInBlock) {
            const auto from = static_cast<std::ptrdiff_t>(left.size());
            const int count = std::min(framesInBlock, frames - done);
            left.resize(left.size() + static_cast<std::size_t>(count));
            right.resize(left.size());
            engine.process(&*(left.begin() + from), &*(right.begin() + from), count);
        }
    }

    float loudest(int from, int to) const
    {
        float loudestSoFar = 0;
        for (int frame = from; frame < to; ++frame)
            loudestSoFar = std::max(loudestSoFar, std::abs(at(frame)));
        return loudestSoFar;
    }

    float largestJump(int from, int to) const
    {
        float largest = 0;
        for (int frame = from + 1; frame < to; ++frame)
            largest = std::max(largest, std::abs(at(frame) - at(frame - 1)));
        return largest;
    }

    /// The sound that was made at this frame. It came a little later out of the limiter.
    float at(int frame) const { return left.at(static_cast<std::size_t>(frame + engine.delayFrames())); }
    int frames() const { return static_cast<int>(left.size()) - engine.delayFrames(); }

    LiveEngine engine;
    std::vector<float> left, right;
};

/// Whether the sound from `now` on is the one before `then`, backwards.
bool isMirrored(const Rig& rig, int now, int then, int frames, int first = 0)
{
    for (int frame = first; frame < frames; ++frame)
        if (rig.at(now + frame) != rig.at(then - 1 - frame))
            return false;
    return true;
}

} // namespace

TEST_CASE("what is heard is the same to the last sample with and without the kept sound")
{
    Song song = songWithNotes(3);
    song.shuffle = Shuffle{40};
    Rig kept(song), plain(song, std::nullopt);
    for (Rig* rig : {&kept, &plain}) {
        rig->engine.setMetronome(true);
        rig->engine.play({0, 0});
        rig->hear(10 * step);
        rig->engine.keyDown(5, Note{});
        rig->hear(5 * step, rig == &kept ? 480 : 3333);
        rig->engine.setDirection(PlayDirection::backwards);
        rig->hear(5 * step);
        rig->engine.stop();
        rig->hear(step);
    }
    REQUIRE(kept.loudest(0, 15 * step) > 0.05f);
    CHECK(kept.left == plain.left);
    CHECK(kept.right == plain.right);
}

TEST_CASE("the kept sound begins with its last sample and has all of them, also with maximizers and a shuffle")
{
    Song song = songWithNotes(3);
    SUBCASE("as it is") {}
    SUBCASE("at another tempo") { song.tempo = Tempo{137}; }
    SUBCASE("with a shuffle") { song.shuffle = Shuffle{60}; }
    SUBCASE("with maximizers")
    {
        song.masterEffects[0] = Maximizer{.loudness = MaximizerLoudness{0}};
        song.masterEffects[1] = Maximizer{.loudness = MaximizerLoudness{0}};
    }
    SUBCASE("with a maximizer in a group") { song.trackGroups[0].effects[0] = Maximizer{}; }
    SUBCASE("with echoes of the tracks")
    {
        song.effects[0] = Delay{};
        song.tracks[1].sends.fill(Volume{40});
    }
    SUBCASE("with echoes of a group") { song.trackGroups[0].effects[0] = Delay{}; }
    SUBCASE("with a reverb on Master") { song.masterEffects[0] = Reverb{}; }
    Rig rig(song);
    const int lateInSong = rig.engine.delayFrames();
    rig.engine.play({0, 0});
    const int turn = 40 * step + 1234;
    rig.hear(turn);
    rig.engine.playSoundBackwards();
    rig.hear(35 * step);
    CHECK(rig.engine.delayFrames() >= lateInSong);
    REQUIRE(rig.loudest(turn, turn + 30 * step) > 0.05f);
    CHECK(isMirrored(rig, turn, turn, 34 * step));
}

TEST_CASE("the playhead goes along with the kept sound, and says so")
{
    Rig rig(songWithNotes(2));
    rig.engine.play({0, 0});
    rig.hear(5 * step + step / 2);
    while (rig.engine.nextStepCrossing()) {
    }
    rig.engine.playSoundBackwards();
    rig.hear(2 * step);
    const auto turned = rig.engine.nextStepCrossing();
    REQUIRE(turned);
    CHECK(turned->position == PlayPosition{0, 5});
    CHECK(turned->hasKeptSound);
    CHECK(turned->direction == PlayDirection::backwards);
    CHECK(turned->from == doctest::Approx(0.5));
    const auto next = rig.engine.nextStepCrossing();
    REQUIRE(next);
    CHECK(next->position == PlayPosition{0, 4});
    CHECK(next->from == 1.0);
    CHECK(rig.engine.playhead().position == PlayPosition{0, 3});
}

TEST_CASE("after the kept sound, the step begins as after a jump")
{
    Song song = songWithNotes(2);
    SUBCASE("as it is") {}
    SUBCASE("with a shuffle") { song.shuffle = Shuffle{60}; }
    SUBCASE("with automation")
    {
        for (const int at : {0, 5, 10, 15})
            song.patterns[0].automation[{at % 4, at}].changes = {{"master.volume", 40.0 + at}};
    }
    Rig rig(song), fresh(song);
    const int turn = 12 * step;
    rig.engine.play({0, 0});
    rig.hear(turn);
    rig.engine.playSoundBackwards();
    rig.hear(3 * step + step / 2); // Step 8 of 0 to 31 is half over.
    rig.engine.setDirection(PlayDirection::forwards);
    rig.hear(step / 3);
    CHECK(rig.engine.playhead().position.step == 8);
    CHECK(isMirrored(rig, turn, turn, 3 * step + step / 2));
    rig.hear(6 * step);
    CHECK(rig.engine.playhead().position.step == 13);

    fresh.engine.play({0, 8});
    fresh.hear(5 * step);
    const int edge = turn + 4 * step;
    REQUIRE(fresh.loudest(fade, 4 * step) > 0.05f);
    for (int frame = fade; frame < 4 * step; ++frame)
        REQUIRE(rig.at(edge + frame) == fresh.at(frame));
}

TEST_CASE("from the kept sound to the notes, the step before is the first with its notes")
{
    Rig rig(songWithNotes(2));
    rig.engine.play({0, 0});
    rig.hear(12 * step);
    rig.engine.playSoundBackwards();
    rig.hear(3 * step + step / 2);
    rig.engine.setDirection(PlayDirection::backwards);
    rig.hear(2 * step);

    Rig fresh(songWithNotes(2));
    fresh.engine.setDirection(PlayDirection::backwards);
    fresh.engine.play({0, 7});
    fresh.hear(2 * step);
    const int edge = 16 * step;
    for (int frame = fade; frame < step; ++frame)
        REQUIRE(rig.at(edge + frame) == fresh.at(frame));
}

TEST_CASE("the kept sound goes on from where the playhead is")
{
    Rig rig(songWithNotes(2));
    rig.engine.play({0, 0});
    rig.hear(12 * step);
    rig.engine.setDirection(PlayDirection::backwards);
    rig.hear(5000);
    rig.engine.playSoundBackwards();
    rig.hear(4 * step);
    CHECK(isMirrored(rig, 12 * step + 5000, 12 * step - 5000, 3 * step, fade));
}

TEST_CASE("in a loop, the last step comes before the first one, from the newest time that it was heard")
{
    Rig rig(songWithNotes(2));
    rig.engine.setOptions({.loopPattern = true});
    rig.engine.play({0, 0});
    const int turn = 37 * step;
    rig.hear(turn);
    rig.engine.playSoundBackwards();
    rig.hear(turn + 4 * step);
    REQUIRE(rig.loudest(2 * turn + fade, 2 * turn + 3 * step) > 0.05f);
    CHECK(isMirrored(rig, 2 * turn, stepCount * step, 3 * step, fade));
}

TEST_CASE("half speed makes the kept sound an octave lower at once")
{
    Rig rig(songWithNotes(2));
    rig.engine.play({0, 0});
    const int turn = 12 * step;
    rig.hear(turn);
    rig.engine.playSoundBackwards();
    rig.hear(step);
    rig.engine.setHalfSpeed(true);
    rig.hear(4 * step);
    CHECK(rig.engine.playhead().position.step == 9);
    for (int frame = 0; frame < step; ++frame)
        REQUIRE(rig.at(turn + step + 2 * frame) == rig.at(turn - step - 1 - frame));
}

TEST_CASE("what was not heard, or too long ago, is silent, and keys sound over it")
{
    Rig rig(songWithNotes(2), 3 * step);
    rig.engine.play({0, 0});
    rig.hear(10 * step);
    rig.engine.playSoundBackwards();
    rig.hear(3 * step);
    CHECK(rig.loudest(10 * step, 12 * step) > 0.02f);
    rig.hear(3 * step);
    CHECK(rig.loudest(13 * step + fade, 15 * step) == 0);
    CHECK(rig.engine.playhead().state == PlayState::playing);
    rig.engine.keyDown(5, Note{});
    rig.hear(step);
    CHECK(rig.loudest(16 * step, 16 * step + step / 2) > 0.02f);
}

TEST_CASE("the pictures of the tracks and effects rest while the kept sound plays, and the level of the song does not")
{
    Song song = songWithNotes(2);
    song.masterEffects[0] = Compressor{.threshold = CompressorThreshold{-36}};
    Rig rig(song);
    rig.engine.watchCompressors(true);
    rig.engine.play({0, 0});
    rig.hear(20 * step);
    REQUIRE(rig.engine.takeLevels().tracks[0] > 0);
    REQUIRE(rig.engine.takeSquash() != SquashOfPlaces{});
    rig.engine.playSoundBackwards();
    rig.hear(step);
    rig.engine.takeLevels();
    rig.engine.takeSquash();
    rig.hear(4 * step);
    const Levels levels = rig.engine.takeLevels();
    CHECK(levels.tracks == Levels{}.tracks);
    CHECK(levels.groups == Levels{}.groups);
    CHECK(levels.song > 0.02f);
    CHECK(rig.engine.takeSquash() == SquashOfPlaces{});
}

TEST_CASE("the click is not kept, and goes on by the steps")
{
    const Song silent = songWithFourPatterns();
    Rig sound(silent), notes(silent);
    for (Rig* rig : {&sound, &notes}) {
        rig->engine.setMetronome(true);
        rig->engine.play({0, 0});
        rig->hear(9 * step + 1000);
    }
    sound.engine.playSoundBackwards();
    notes.engine.setDirection(PlayDirection::backwards);
    for (Rig* rig : {&sound, &notes})
        rig->hear(9 * step);
    REQUIRE(sound.loudest(10 * step, 18 * step) > 0.1f);
    CHECK(sound.left == notes.left);
}

TEST_CASE("stop ends the kept sound, and the next play begins with what was heard at the end of its step")
{
    Rig rig(songWithNotes(2));
    rig.engine.play({0, 0});
    rig.hear(12 * step);
    rig.engine.playSoundBackwards();
    rig.hear(step);
    rig.engine.stop();
    rig.hear(step);
    CHECK(rig.loudest(13 * step + fade, 14 * step - 200) == 0);
    rig.engine.play({0, 5});
    rig.hear(3 * step);
    CHECK(rig.engine.playhead().position.step == 3);
    CHECK(isMirrored(rig, 14 * step, 6 * step, 2 * step, fade));
}

TEST_CASE("the kept sound of a song that has taken over does not come to what the other one played")
{
    Rig rig(songWithNotes(2));
    rig.engine.play({0, 0});
    rig.hear(8 * step);
    rig.engine.changeSongs();
    rig.send(songWithNotes(4));
    rig.engine.play({1, 0});
    rig.hear(8 * step);
    rig.engine.playSoundBackwards();
    rig.hear(12 * step);
    CHECK(isMirrored(rig, 16 * step, 16 * step, 7 * step));
    CHECK(rig.loudest(24 * step + fade, 27 * step) == 0);
    CHECK(rig.engine.playhead().position == PlayPosition{1, 4});
}

TEST_CASE("nothing clicks, however often the song turns round and whatever changes meanwhile")
{
    Song song = songWithNotes(5);
    song.shuffle = Shuffle{50};
    song.masterEffects[0] = Maximizer{.loudness = MaximizerLoudness{0}};
    Rig forwards(song);
    forwards.engine.play({0, 0});
    forwards.hear(160 * step);
    Rig rig(song);
    rig.engine.play({0, 0});
    rig.hear(8 * step);
    unsigned seed = 11;
    const auto below = [&seed](unsigned count) {
        seed = seed * 1103515245u + 12345u;
        return static_cast<int>((seed >> 16) % count);
    };
    for (int turn = 0; turn < 60; ++turn) {
        const int way = below(4);
        if (way < 2)
            rig.engine.setDirection(way == 0 ? PlayDirection::forwards : PlayDirection::backwards);
        else
            rig.engine.playSoundBackwards();
        if (below(4) == 0) {
            song.tempo = Tempo{90 + below(80)};
            rig.send(song);
        }
        if (below(6) == 0)
            rig.engine.setHalfSpeed(below(2) == 0);
        if (below(8) == 0)
            rig.engine.jumpTo({below(5), below(stepCount)});
        rig.hear(500 + below(16000), 64 + below(900));
    }
    REQUIRE(rig.loudest(8 * step, rig.frames()) > 0.05f);
    CHECK(rig.largestJump(8 * step, rig.frames()) < 2 * forwards.largestJump(0, forwards.frames()));
}

TEST_CASE("the sound thread allocates nothing while the sound is kept and played")
{
    Rig rig(songWithNotes(2));
    std::array<float, 480> left{}, right{};
    const auto hear = [&](int blocks) {
        for (int block = 0; block < blocks; ++block)
            rig.engine.process(left.data(), right.data(), 480);
    };
    rig.engine.play({0, 0});
    hear(1);
    const std::size_t before = allocationsOnThisThread();
    hear(100);
    CHECK(rig.engine.playSoundBackwards());
    hear(150);
    CHECK(rig.engine.setDirection(PlayDirection::forwards));
    hear(50);
    CHECK(allocationsOnThisThread() == before);
}

TEST_CASE("another sample rate forgets the kept sound, and the song goes on in the same way")
{
    Rig rig(songWithNotes(2));
    rig.engine.play({0, 0});
    rig.hear(10 * step);
    rig.engine.playSoundBackwards();
    rig.hear(step);
    rig.engine.prepare(44100, 480);
    rig.left.clear();
    rig.right.clear();
    rig.hear(3 * step);
    CHECK(rig.loudest(0, 2 * step) == 0);
    CHECK(rig.engine.playhead().position.step < 9);
}
