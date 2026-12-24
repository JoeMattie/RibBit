#include "core/edit/Editor.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/SongCommands.h"
#include "synth/engine/LiveEngine.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <memory>
#include <thread>
#include <vector>

using namespace iconsequence;

namespace {

/// The engine with one second of sound memory, driven by hand instead of by a sound card.
struct Rig {
    explicit Rig(const Editor& editor)
    {
        engine.prepare(48000.0, 480);
        engine.setSong(editor.snapshot());
    }

    float loudestOf(int frames)
    {
        engine.process(left.data(), right.data(), frames);
        float loudest = 0;
        for (int frame = 0; frame < frames; ++frame)
            loudest = std::max(loudest, std::abs(left[frame]));
        return loudest;
    }

    LiveEngine engine;
    std::vector<float> left = std::vector<float>(48000);
    std::vector<float> right = std::vector<float>(48000);
};

constexpr PatternId firstPattern{1};

} // namespace

TEST_CASE("the playhead follows play and stop")
{
    const Editor editor;
    Rig rig(editor);
    rig.engine.play({firstPattern, 0, 0});
    rig.loudestOf(6000 * 3 + 1); // Three steps of 6000 samples, and into the fourth.
    CHECK(rig.engine.playhead().state == PlayState::playing);
    CHECK(rig.engine.playhead().position == PlayPosition{firstPattern, 0, 3});

    rig.engine.stop();
    rig.loudestOf(480);
    CHECK(rig.engine.playhead().state == PlayState::stopped);
    CHECK(rig.engine.playhead().position.step == 3);
}

TEST_CASE("an edit made while playing is heard")
{
    Editor editor;
    Rig rig(editor);
    rig.engine.play({firstPattern, 0, 0});
    CHECK(rig.loudestOf(3000) == 0.0f);
    REQUIRE(editor.apply(setSlot(firstPattern, {2, 1}, Note{})).ok());
    rig.engine.setSong(editor.snapshot());
    CHECK(rig.loudestOf(3000) == 0.0f);
    CHECK(rig.loudestOf(3000) > 0.01f);
    CHECK(rig.engine.takeLevels().tracks[2] > 0.01f);
    CHECK(rig.engine.takeLevels().tracks[2] == 0.0f);
}

TEST_CASE("a slot can be heard while stopped, for one beat")
{
    Editor editor;
    REQUIRE(editor.apply(setSlot(firstPattern, {0, 9}, Note{})).ok());
    Rig rig(editor);
    rig.engine.soundSlot(firstPattern, {0, 9});
    CHECK(rig.loudestOf(24000) > 0.01f);
    rig.loudestOf(4800); // The fade-out.
    CHECK(rig.loudestOf(4800) == 0.0f);
    CHECK(rig.engine.playhead().state == PlayState::stopped);
}

TEST_CASE("a key sounds until it is let go")
{
    const Editor editor;
    Rig rig(editor);
    rig.engine.keyDown(4, Note{});
    rig.loudestOf(48000);
    CHECK(rig.loudestOf(48000) > 0.01f);
    rig.engine.keyUp(4);
    rig.loudestOf(4800);
    CHECK(rig.loudestOf(480) == 0.0f);
}

TEST_CASE("a key that is let go late does not stop the song's own note")
{
    Editor editor;
    REQUIRE(editor.apply(setSlot(firstPattern, {4, 1}, Note{})).ok());
    Rig rig(editor);
    rig.engine.play({firstPattern, 0, 0});
    rig.engine.keyDown(4, Note{.pitch = Pitch{72}});
    rig.loudestOf(6001); // The song's own note has just started.
    rig.engine.keyUp(4);
    rig.loudestOf(4800);
    CHECK(rig.loudestOf(480) > 0.01f);
}

TEST_CASE("the engine is settled when the playhead shows the effect of every command")
{
    const Editor editor;
    Rig rig(editor);
    CHECK(rig.engine.settled());
    rig.engine.play({firstPattern, 0, 7});
    rig.engine.setOptions({.loopPattern = true});
    CHECK_FALSE(rig.engine.settled());
    CHECK(rig.engine.playhead().state == PlayState::stopped);
    rig.loudestOf(1);
    CHECK(rig.engine.settled());
    CHECK(rig.engine.playhead().state == PlayState::playing);
    CHECK(rig.engine.playhead().position.step == 7);

    rig.engine.jumpTo({firstPattern, 0, 20});
    CHECK_FALSE(rig.engine.settled());
    rig.loudestOf(1);
    CHECK(rig.engine.settled());
    CHECK(rig.engine.playhead().position.step == 7);
    rig.loudestOf(6000);
    CHECK(rig.engine.playhead().position.step == 20);
}

TEST_CASE("the sound thread never allocates")
{
    Editor editor;
    for (int track = 0; track < trackCount; ++track)
        for (int step = 0; step < stepCount; ++step)
            REQUIRE(editor.apply(setSlot(firstPattern, {track, step}, Note{.glide = step % 3 == 0})).ok());
    REQUIRE(editor.apply(setTempo(Tempo{280})).ok());
    REQUIRE(editor.apply(setShuffle(Shuffle{100})).ok());
    Rig rig(editor);
    rig.engine.play({firstPattern, 0, 0});
    rig.engine.soundStep(firstPattern, 4);

    const std::size_t before = allocationsOnThisThread();
    for (const int frames : {1, 480, 48000})
        rig.engine.process(rig.left.data(), rig.right.data(), frames);
    CHECK(allocationsOnThisThread() == before);

    editor.apply(setTempo(Tempo{40})).ok();
    CHECK(allocationsOnThisThread() > before);
}

TEST_CASE("songs and commands can be sent while another thread plays")
{
    Editor editor;
    Rig rig(editor);
    std::atomic<bool> finished{false};
    std::thread soundThread([&] {
        while (!finished)
            rig.loudestOf(64);
    });
    for (int round = 0; round < 2000; ++round) {
        const Slot slot = round % 2 == 0 ? Slot{Note{}} : Slot{Empty{}};
        REQUIRE(editor.apply(setSlot(firstPattern, {0, round / 2 % stepCount}, slot)).ok());
        rig.engine.setSong(editor.snapshot());
        if (round % 50 == 0)
            rig.engine.play({firstPattern, 0, round % stepCount});
        CHECK(rig.engine.playhead().position.step < stepCount);
    }
    while (!rig.engine.settled())
        std::this_thread::yield();
    finished = true;
    soundThread.join();
    CHECK(rig.engine.playhead().state == PlayState::playing);
}
