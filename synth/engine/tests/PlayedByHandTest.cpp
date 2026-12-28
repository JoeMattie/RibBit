// What live recording asks of the engine: to play a key in place of a step of the song, and to let go on a step.

#include "core/edit/Editor.h"
#include "core/edit/SlotCommands.h"
#include "synth/engine/LiveEngine.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <optional>
#include <thread>
#include <vector>

using namespace iconsequence;

namespace {

constexpr int stepFrames = 6000; // At 120 BPM and 48,000 samples a second.
constexpr int track = 3;
const Note key{.pitch = Pitch{64}};

/// Plays an empty song from its first step, whose visit is number 1.
struct Rig {
    Rig()
    {
        engine.prepare(48000.0, 480);
        engine.setSong(editor.snapshot());
        engine.play({0, 0});
    }

    void write(int step, const Slot& slot)
    {
        REQUIRE(editor.apply(setSlot(0, {track, step}, slot)).ok());
        engine.setSong(editor.snapshot());
    }

    void hear(int frames)
    {
        std::vector<float> left(static_cast<std::size_t>(frames)), right(left);
        engine.process(left.data(), right.data(), frames);
        heard.insert(heard.end(), left.begin(), left.end());
    }

    float loudestOf(int frames)
    {
        hear(frames);
        float loudest = 0;
        for (auto sample = heard.end() - frames; sample != heard.end(); ++sample)
            loudest = std::max(loudest, std::abs(*sample));
        return loudest;
    }

    Editor editor;
    LiveEngine engine;
    std::vector<float> heard;
};

/// So long that a note which was let go has died away.
constexpr int releaseFrames = 24000;

} // namespace

TEST_CASE("a key for the next step sounds in place of what the song has there")
{
    const auto play = [](const Slot& onStep2, std::optional<std::uint32_t> visit) {
        Rig rig;
        rig.write(1, onStep2);
        rig.hear(5000);
        rig.engine.keyDown(track, key, visit);
        rig.hear(stepFrames * 3);
        return rig.heard;
    };
    const auto keyAlone = play(Empty{}, std::nullopt);
    CHECK(play(key, 2) == keyAlone); // The new note may be in the song by then, and does not start twice.
    CHECK(play(Note{.pitch = Pitch{40}}, 2) == keyAlone);
    CHECK(play(Stop{}, 2) == keyAlone);
    CHECK(play(key, std::nullopt) != keyAlone);
    CHECK(play(key, 1) != keyAlone);
}

TEST_CASE("a key that goes up for the next step is let go on its first sample")
{
    const auto play = [](bool onStep, const Slot& onStep3) {
        Rig rig;
        rig.write(2, onStep3);
        rig.hear(100);
        rig.engine.keyDown(track, key, 1);
        rig.hear(stepFrames + 900);
        if (onStep)
            rig.engine.keyUp(track, 3);
        rig.hear(stepFrames - 1000);
        if (!onStep)
            rig.engine.keyUp(track);
        rig.hear(stepFrames * 2);
        return rig.heard;
    };
    const auto letGoByHand = play(false, Empty{});
    CHECK(play(true, Empty{}) == letGoByHand);
    CHECK(play(true, Stop{}) == letGoByHand); // Live recording has written it there by then.
    CHECK(play(true, Note{}) == play(false, Note{}));
}

TEST_CASE("a key that goes up for a step that plays already is let go at once")
{
    Rig rig;
    rig.hear(100);
    rig.engine.keyDown(track, key, 1);
    rig.hear(stepFrames);
    rig.engine.keyUp(track, 2);
    rig.hear(releaseFrames);
    CHECK(rig.loudestOf(480) == 0.0f);
}

TEST_CASE("a key of live recording can still be let go after a glide of the song has carried it on")
{
    using Visit = std::optional<std::uint32_t>;
    const auto endsAfterGlide = [](Visit from, Visit until) {
        Rig rig;
        rig.write(1, Note{.pitch = Pitch{76}, .glide = true});
        rig.hear(100);
        rig.engine.keyDown(track, key, from);
        rig.hear(stepFrames);
        CHECK(rig.loudestOf(480) > 0.01f);
        rig.engine.keyUp(track, until);
        rig.hear(stepFrames + releaseFrames);
        return rig.loudestOf(480) == 0.0f;
    };
    CHECK(endsAfterGlide(1, 2));
    CHECK(endsAfterGlide(1, 3));
    CHECK_FALSE(endsAfterGlide(std::nullopt, std::nullopt)); // The song has taken the track over.
}

TEST_CASE("a key that is let go for the step of a glide ends one step later")
{
    Rig rig;
    rig.write(1, Note{.pitch = Pitch{76}, .glide = true});
    rig.hear(100);
    rig.engine.keyDown(track, key, 1);
    rig.hear(1000);
    rig.engine.keyUp(track, 2);
    rig.hear(stepFrames * 2 - 1600);
    CHECK(rig.loudestOf(480) > 0.01f);
    rig.hear(releaseFrames);
    CHECK(rig.loudestOf(480) == 0.0f);
}

TEST_CASE("a step that is left out is silent once, and a key can be let go with it")
{
    Rig rig;
    rig.write(1, key);
    rig.write(2, Stop{});
    rig.hear(5000);
    rig.engine.leaveOut(track, 2);
    CHECK(rig.loudestOf(stepFrames * 2) == 0);

    rig.engine.keyDown(track, key);
    rig.engine.keyUp(track, 5);
    rig.engine.leaveOut(track, 5);
    rig.hear(stepFrames * 2 + releaseFrames);
    CHECK(rig.loudestOf(480) == 0);
}

TEST_CASE("a second key goes on sounding when the first one was to end")
{
    Rig rig;
    rig.hear(100);
    rig.engine.keyDown(track, key, 1);
    rig.hear(100);
    rig.engine.keyUp(track, 2);
    rig.engine.keyDown(track, Note{.pitch = Pitch{67}}, 1);
    rig.hear(stepFrames + releaseFrames);
    CHECK(rig.loudestOf(480) > 0.01f);
}

TEST_CASE("a key that has gone up does not sound for ever when the step never comes")
{
    Rig rig;
    rig.hear(100);
    rig.engine.keyDown(track, key, 1);
    rig.hear(100);
    rig.engine.keyUp(track, 2);

    SUBCASE("playback starts again") { rig.engine.play({0, 0}); }
    SUBCASE("playback stops") { rig.engine.stop(); }
    SUBCASE("playback jumps") { rig.engine.jumpTo({0, 9}); }
    rig.hear(stepFrames + releaseFrames);
    CHECK(rig.loudestOf(480) == 0.0f);
}

TEST_CASE("keys for a step cost the sound thread no memory")
{
    Rig rig;
    rig.hear(100);
    std::vector<float> left(480), right(480);
    for (std::uint32_t visit = 1; visit < 40; ++visit) {
        rig.engine.keyDown(track, key, visit);
        rig.engine.keyUp(track, visit + 1);
        const std::size_t before = allocationsOnThisThread();
        for (int block = 0; block < 12; ++block)
            rig.engine.process(left.data(), right.data(), 480);
        CHECK(allocationsOnThisThread() == before);
    }
}

TEST_CASE("keys for a step can be sent, and all readers can follow, while another thread plays")
{
    Rig rig;
    std::atomic<bool> finished{false};
    std::thread soundThread([&] {
        while (!finished)
            rig.hear(64);
    });
    std::uint32_t seenByLine = 0, seenByRecording = 0, seenByMixer = 0;
    const auto follow = [&] {
        while (const auto step = rig.engine.nextStepCrossing(StepReader::line))
            seenByLine = step->visit;
        while (const auto step = rig.engine.nextStepCrossing(StepReader::recording))
            seenByRecording = step->visit;
        while (const auto step = rig.engine.nextStepCrossing(StepReader::mixer))
            seenByMixer = step->visit;
    };
    while (seenByRecording < 200) {
        follow();
        const std::uint32_t next = seenByRecording + 1;
        if (rig.engine.hasRoomFor(2)) {
            rig.engine.keyDown(track, key, next);
            rig.engine.keyUp(track, next + 1);
        }
        std::this_thread::yield();
    }
    finished = true;
    soundThread.join();
    follow();
    CHECK(seenByLine == seenByRecording);
    CHECK(seenByMixer == seenByRecording);
}

TEST_CASE("keys that are added to a key change its chord, and never a note of the song or of another track")
{
    ArpPitches chord;
    chord.set(0, 0);
    chord.set(1, 7);
    const auto play = [&](std::optional<int> trackOfChord, bool songTakesOver, bool isLetGo) {
        Rig rig;
        if (songTakesOver)
            rig.write(1, Note{.pitch = Pitch{40}});
        rig.hear(100);
        rig.engine.keyDown(track, key);
        rig.hear(stepFrames);
        if (isLetGo)
            rig.engine.keyUp(track);
        if (trackOfChord)
            rig.engine.keyChord(*trackOfChord, chord);
        rig.hear(stepFrames * 2);
        return rig.heard;
    };
    CHECK(play(track, false, false) != play(std::nullopt, false, false));
    CHECK(play(track + 1, false, false) == play(std::nullopt, false, false));
    CHECK(play(track, true, false) == play(std::nullopt, true, false));
    CHECK(play(track, false, true) == play(std::nullopt, false, true));
}

TEST_CASE("a chord can come in the same block as its first key")
{
    ArpPitches chord;
    chord.set(0, 0);
    chord.set(1, 7);
    const auto play = [&](bool isWithChord) {
        Rig rig;
        rig.engine.keyDown(track, key);
        if (isWithChord)
            rig.engine.keyChord(track, chord);
        rig.hear(stepFrames * 2); // The second pitch comes after a step.
        return rig.heard;
    };
    CHECK(play(true) != play(false));
}
