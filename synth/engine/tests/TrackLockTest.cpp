// Instrument Track Lock Mode as it is heard in the app.

#include "core/edit/Editor.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/TrackLockCommands.h"
#include "synth/engine/LiveEngine.h"
#include "tests/support/AllocationCount.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <memory>
#include <thread>
#include <vector>

using namespace iconsequence;

namespace {

constexpr int stepFrames = 6000; // At 120 BPM and 48,000 samples a second.

/// The pattern stands in the first, the third and the fourth row, with a note on two of its tracks. No two instruments
/// sound the same.
Song sharedPattern()
{
    Song song = songOf({.id = patternWithNumber(0)});
    Column& column = song.order.at(0);
    column.at(2) = column.at(3) = column.at(0);
    for (const int step : {0, 3, 9, 12, 20, 26}) {
        slotIn(song, 0, {0, step}) = Note{.pitch = Pitch{50 + step}};
        slotIn(song, 0, {1, step + 2}) = Note{.pitch = Pitch{60 + step}, .glide = step > 12};
    }
    song.instruments.clear();
    for (int number = 1; number <= trackCount; ++number)
        song.instruments.push_back({.name = "Sound",
            .controls = {{"waveform", number % 2 == 0 ? "saw" : "organ"}, {"tune", static_cast<double>(number)}}});
    return song;
}

/// An editor whose song goes to an engine after every change, as in the app. Track Lock is on.
struct App {
    App()
    {
        engine.prepare(48000, stepFrames);
        editor.onChange = [this] { engine.setSong(editor.snapshot()); };
        REQUIRE(editor.apply(switchTrackLockOn({})).ok());
    }

    std::vector<float> play(int frames)
    {
        std::vector<float> left(static_cast<std::size_t>(frames));
        std::vector<float> right(left.size());
        engine.process(left.data(), right.data(), frames);
        left.insert(left.end(), right.begin(), right.end());
        return left;
    }

    Editor editor{sharedPattern()};
    LiveEngine engine;
};

float loudest(const std::vector<float>& sound)
{
    return std::abs(*std::ranges::max_element(sound, {}, [](float sample) { return std::abs(sample); }));
}

} // namespace

TEST_CASE("switching Track Lock off, and Undo and Redo of it, change no sample of what plays")
{
    App stays;
    App switches;
    App loses; // What it would be if each row fell back to the instruments of the topmost one.
    for (App* app : {&stays, &switches, &loses})
        REQUIRE(app->engine.play({0, 0}));
    CHECK(stays.play(7 * stepFrames + 1234) == switches.play(7 * stepFrames + 1234));
    loses.play(7 * stepFrames + 1234);

    Song withoutCopies = loses.editor.song();
    withoutCopies.trackLock = false;
    loses.engine.setSong(std::make_shared<const Song>(withoutCopies));
    REQUIRE(switches.editor.apply(switchTrackLockOff()).ok());
    for (int turn = 0; turn < 5; ++turn) {
        CAPTURE(turn);
        const auto expected = stays.play(9 * stepFrames + 321);
        REQUIRE(loudest(expected) > 0.05f);
        const bool isSame = switches.play(9 * stepFrames + 321) == expected;
        CHECK(isSame);
        const bool isSameWithoutCopies = loses.play(9 * stepFrames + 321) == expected;
        CHECK_FALSE(isSameWithoutCopies);
        REQUIRE((switches.editor.song().trackLock ? switches.editor.redo() : switches.editor.undo()));
    }
}

TEST_CASE("with Track Lock on, a tapped slot sounds with the instrument of its track, whatever the note holds")
{
    const auto tapped = [](int instrumentInNote) {
        App app;
        Song song = app.editor.song();
        slotIn(song, 0, {8, 0}) = Note{.instrument = InstrumentNumber{instrumentInNote}};
        app.engine.setSong(std::make_shared<const Song>(song));
        REQUIRE(app.engine.slotDown(0, {8, 0}));
        return app.play(stepFrames);
    };
    const auto expected = tapped(9);
    CHECK(loudest(expected) > 0.05f);
    const bool isSame = tapped(99) == expected;
    CHECK(isSame);
}

TEST_CASE("Track Lock can be switched on one thread while the sound comes from another")
{
    App app;
    REQUIRE(app.engine.play({0, 0}));
    std::atomic<int> blocks{0};
    std::atomic<bool> isEnding{false};
    std::size_t allocations = 0;
    std::thread soundCard([&] {
        std::vector<float> left(1024);
        std::vector<float> right(1024);
        while (!isEnding) {
            const std::size_t before = allocationsOnThisThread();
            app.engine.process(left.data(), right.data(), 1024);
            allocations += allocationsOnThisThread() - before;
            ++blocks;
            std::this_thread::yield();
        }
    });
    for (int turn = 0; turn < 200; ++turn) {
        const Command command = app.editor.song().trackLock ? switchTrackLockOff() : switchTrackLockOn({});
        const bool isDone = app.editor.apply(command).ok();
        CHECK(isDone);
        for (const int before = blocks; blocks == before;)
            std::this_thread::yield();
    }
    isEnding = true;
    soundCard.join();
    CHECK(allocations == 0);
    CHECK(app.engine.playhead().state == PlayState::playing);
}
