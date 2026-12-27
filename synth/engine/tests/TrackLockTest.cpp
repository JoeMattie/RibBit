// Instrument Track Lock Mode as it is heard in the app.

#include "core/edit/Editor.h"
#include "core/edit/InstrumentCommands.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/SongCommands.h"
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

/// A song and its engine, where every edit goes to the engine at once.
struct SoundSession {
    explicit SoundSession(Song songToUse) : editor{std::move(songToUse)}
    {
        engine.prepare(48000, stepFrames);
        editor.onChange = [this] { engine.setSong(editor.snapshot()); };
        engine.setSong(editor.snapshot());
    }

    std::vector<float> render(int frames)
    {
        std::vector<float> left(static_cast<std::size_t>(frames));
        std::vector<float> right(left.size());
        engine.process(left.data(), right.data(), frames);
        return left;
    }

    std::vector<float> renderSteps(int steps) { return render(steps * stepFrames); }
    void apply(const Command& command) { REQUIRE(editor.apply(command).ok()); }

    Editor editor;
    LiveEngine engine;
};

/// Pattern 0 in the last row of the first column has notes on track 16 at steps 1 and 5. The next column has a note on
/// track 1 and a Stop on track 16.
Song removedInstrumentSong()
{
    Song song = makeNewSong();
    song.patterns.clear();
    Pattern playing{.id = patternWithNumber(0)};
    for (const int step : {0, 4})
        playing.at({3, step}) = Note{.pitch = Pitch{60}, .instrument = InstrumentNumber{1}};
    Pattern next{.id = patternWithNumber(1)};
    for (int step = 0; step < stepCount; ++step)
        next.at({0, step}) = Note{.pitch = Pitch{64}, .instrument = InstrumentNumber{1}};
    Pattern stop{.id = patternWithNumber(2)};
    stop.at({3, 0}) = Stop{};
    song.patterns = {playing, next, stop};
    Column first;
    first.at(3) = patternWithNumber(0);
    Column second;
    second.at(0) = patternWithNumber(1);
    second.at(3) = patternWithNumber(2);
    song.order = {first, second};
    return song;
}

/// Rows 0 and 2 share pattern 0, with a held note on its last track's step 31. The next column is empty where
/// the held note rings on.
Song sharedLastNoteSong(Pitch pitch = Pitch{60})
{
    Song song = makeNewSong();
    song.patterns.clear();
    Pattern first{.id = patternWithNumber(0)};
    first.at({0, stepCount - 1}) = Note{.pitch = pitch, .instrument = InstrumentNumber{1}};
    Pattern second{.id = patternWithNumber(1)};
    second.at({0, stepCount - 1}) = Note{.pitch = pitch, .instrument = InstrumentNumber{1}};
    Pattern empty{.id = patternWithNumber(2)};
    song.patterns = {first, second, empty};
    song.order.clear();
    Column playing;
    playing.at(0) = patternWithNumber(0);
    playing.at(2) = patternWithNumber(0);
    Column next;
    next.at(0) = patternWithNumber(2);
    next.at(2) = patternWithNumber(2);
    song.order = {playing, next};
    return song;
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
        CHECK(isSameWithoutCopies == (turn < 2)); // The next column begins in turn 2.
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

TEST_CASE("with a held note on the last step, a Track Lock switch in one column sounds the same after the boundary as a later one or none")
{
    SUBCASE("a replacement with the same notes")
    {
        SoundSession switched{sharedLastNoteSong()};
        switched.apply(switchTrackLockOn({}));
        REQUIRE(switched.engine.play({0, 0}));
        switched.renderSteps(4);
        switched.apply(setInOrder({0, 2}, patternWithNumber(1)));
        switched.apply(switchTrackLockOff());
        switched.apply(setPitches(0, {{SlotPosition{8, stepCount - 1}, Pitch{72}}}));
        switched.renderSteps(stepCount - 4);
        const auto beyond = switched.renderSteps(2);

        SoundSession control{sharedLastNoteSong()};
        control.apply(switchTrackLockOn({}));
        REQUIRE(control.engine.play({0, 0}));
        control.renderSteps(stepCount);
        control.apply(setInOrder({0, 2}, patternWithNumber(1)));
        control.apply(switchTrackLockOff());
        control.apply(setPitches(0, {{SlotPosition{8, stepCount - 1}, Pitch{72}}}));
        const auto expected = control.renderSteps(2);

        CHECK(loudest(expected) > 0.01f);
        CHECK(beyond == expected);
    }
    SUBCASE("an edit and the switch in one block")
    {
        SoundSession switched{sharedLastNoteSong()};
        switched.apply(switchTrackLockOn({}));
        REQUIRE(switched.engine.play({0, 0}));
        switched.renderSteps(4);
        switched.apply(setPitches(0, {{SlotPosition{0, stepCount - 1}, Pitch{72}}}));
        switched.apply(switchTrackLockOff());
        switched.renderSteps(stepCount - 4);
        const auto beyond = switched.renderSteps(2);

        SoundSession control{sharedLastNoteSong()}; // The same edit without the switch.
        control.apply(switchTrackLockOn({}));
        REQUIRE(control.engine.play({0, 0}));
        control.renderSteps(4);
        control.apply(setPitches(0, {{SlotPosition{0, stepCount - 1}, Pitch{72}}}));
        control.renderSteps(stepCount - 4);
        const auto expected = control.renderSteps(2);

        CHECK(loudest(expected) > 0.01f);
        CHECK(beyond == expected);
    }
    SUBCASE("a song with one instrument, its sounding column deleted, Track Lock on and Undo")
    {
        const auto oneInstrumentSong = [] {
            Song song = makeNewSong();
            for (Pattern& pattern : song.patterns)
                for (int track = 0; track < tracksInPattern; ++track)
                    pattern.at({track, stepCount - 1}) = Note{.pitch = Pitch{60}, .instrument = InstrumentNumber{1}};
            for (int number = rowCount; number < 2 * rowCount; ++number)
                song.patterns.push_back({.id = patternWithNumber(number)});
            Column next;
            for (int row = 0; row < rowCount; ++row)
                next.at(row) = patternWithNumber(rowCount + row);
            song.order.push_back(next);
            return song;
        };
        SoundSession switched{oneInstrumentSong()};
        REQUIRE(switched.engine.play({0, 0}));
        switched.renderSteps(4);
        switched.apply(removeFromOrder(0));
        switched.apply(switchTrackLockOn({}));
        switched.renderSteps(1);
        REQUIRE(switched.editor.undo());
        switched.renderSteps(stepCount - 5);
        const auto beyond = switched.renderSteps(2);

        SoundSession control{oneInstrumentSong()};
        REQUIRE(control.engine.play({0, 0}));
        control.renderSteps(4);
        control.apply(removeFromOrder(0));
        control.renderSteps(stepCount - 4);
        const auto expected = control.renderSteps(2);

        CHECK(loudest(expected) > 0.01f);
        CHECK(beyond == expected);
    }
}

TEST_CASE("with the Track Lock mode changed in a column, a held note still stops with Stop")
{
    SoundSession session{sharedLastNoteSong()};
    session.apply(switchTrackLockOn({}));
    REQUIRE(session.engine.play({0, 0}));
    session.renderSteps(4);
    session.apply(switchTrackLockOff());
    session.renderSteps(stepCount - 4);
    session.engine.takeLevels();
    session.renderSteps(1);
    CHECK(loudest(session.renderSteps(1)) != 0.0f);
    REQUIRE(session.engine.stop());
    session.renderSteps(1);
    CHECK(loudest(session.renderSteps(3)) == 0.0f);
}

TEST_CASE("a new note in an empty pattern that was moved before Track Lock went off sounds in the old row only with that track's instrument")
{
    Song song = makeNewSong();
    song.patterns.clear();
    Pattern empty{.id = patternWithNumber(0)};
    Pattern glide{.id = patternWithNumber(1)};
    glide.at({0, 0}) = Note{.pitch = Pitch{72}, .instrument = InstrumentNumber{9}, .glide = true};
    song.patterns = {empty, glide};
    song.order.clear();
    Column first;
    first.at(2) = patternWithNumber(0);
    Column next;
    next.at(1) = patternWithNumber(0);
    next.at(2) = patternWithNumber(1);
    song.order = {first, next};
    song.instruments.clear();
    for (int number = 0; number < trackCount; ++number)
        song.instruments.push_back({.name = "Sound", .controls = {}, .sound = Identity()});
    song.instruments.at(8).controls["volume"] = 0.0;

    SoundSession session{std::move(song)};
    session.apply(switchTrackLockOn({}));
    REQUIRE(session.engine.play({0, 0}));
    session.renderSteps(4);
    session.apply(movePattern({0, 2}, {0, 1}));
    session.apply(switchTrackLockOff());
    session.renderSteps(1);
    session.apply(setSlot(0, {4, stepCount - 1}, Note{.pitch = Pitch{60}, .instrument = InstrumentNumber{1}}));
    session.renderSteps(stepCount - 6);
    session.engine.takeLevels();
    session.renderSteps(1); // Until the column ends, the note plays in the old row. Instrument 9 is silent.
    const Levels lastStep = session.engine.takeLevels();
    CHECK(lastStep.tracks[8] == 0.0f);
    CHECK(lastStep.tracks[4] == 0.0f);
    session.renderSteps(1); // The next column starts with the glide note on the old row.
    const Levels atStart = session.engine.takeLevels();
    CHECK(atStart.tracks[8] == 0.0f);
    CHECK(atStart.tracks[4] == 0.0f);
    session.renderSteps(stepCount - 1); // In the row where the pattern stands, its last-step note plays.
    const Levels atEnd = session.engine.takeLevels();
    CHECK(atEnd.tracks[4] > 0.01f);
    CHECK(atEnd.tracks[8] == 0.0f);
}

TEST_CASE("one plain Track Lock switch off, on or Undo with a held note leaves the sound after the boundary unchanged")
{
    const auto songWithLastNote = [] {
        Song song = makeNewSong();
        song.patterns.clear();
        Pattern first{.id = patternWithNumber(0)};
        first.at({0, stepCount - 1}) = Note{.pitch = Pitch{60}, .instrument = InstrumentNumber{1}};
        Pattern empty{.id = patternWithNumber(1)};
        song.patterns = {first, empty};
        Column playing;
        playing.at(0) = patternWithNumber(0);
        Column next;
        next.at(0) = patternWithNumber(1);
        song.order = {playing, next};
        return song;
    };
    for (const int kind : {0, 1, 2}) {
        CAPTURE(kind);
        SoundSession switched{songWithLastNote()};
        if (kind == 0) {
            switched.apply(switchTrackLockOn({}));
            REQUIRE(switched.engine.play({0, 0}));
            switched.renderSteps(stepCount);
            switched.apply(switchTrackLockOff());
        } else if (kind == 1) {
            REQUIRE(switched.engine.play({0, 0}));
            switched.renderSteps(stepCount);
            switched.apply(switchTrackLockOn({}));
        } else {
            switched.apply(switchTrackLockOn({}));
            REQUIRE(switched.engine.play({0, 0}));
            switched.renderSteps(stepCount);
            REQUIRE(switched.editor.undo());
        }
        const auto beyond = switched.renderSteps(2);

        SoundSession control{songWithLastNote()};
        if (kind == 2)
            control.apply(switchTrackLockOn({}));
        REQUIRE(control.engine.play({0, 0}));
        control.renderSteps(stepCount);
        const auto expected = control.renderSteps(2);

        CHECK(loudest(expected) > 0.01f);
        CHECK(beyond == expected);
    }
}

TEST_CASE("after Track Lock is switched off in a column, a note of a removed instrument stays silent")
{
    const auto play = [](bool remove) {
        SoundSession session{removedInstrumentSong()};
        session.apply(switchTrackLockOn({}));
        REQUIRE(session.engine.play({0, 0}));
        session.renderSteps(1); // Step 1 starts the note on track 16.
        const Levels first = session.engine.takeLevels();
        CHECK(first.tracks[15] > 0.01f);

        session.apply(switchTrackLockOff());
        if (remove)
            session.apply(removeInstrument(InstrumentNumber{16}));
        session.renderSteps(1); // Step 2 lets a removed note end.
        session.engine.takeLevels();
        const auto middle = session.renderSteps(1); // Step 3.
        const Levels middleLevels = session.engine.takeLevels();
        if (remove) {
            CHECK(loudest(middle) == 0.0f);
            CHECK(middleLevels.tracks[15] == 0.0f);
        } else {
            CHECK(loudest(middle) > 0.01f);
            CHECK(middleLevels.tracks[15] > 0.01f);
        }
        for (int track = 0; track < trackCount; ++track)
            if (track != 15)
                CHECK(middleLevels.tracks[track] == 0.0f);

        const auto rest = session.renderSteps(stepCount - 3); // The rest of the playing column.
        if (remove)
            CHECK(loudest(rest) == 0.0f);
        else
            CHECK(loudest(rest) > 0.01f);
        session.renderSteps(1); // The next column's Stop lets any held note go.
        session.engine.takeLevels();
        const auto next = session.renderSteps(1);
        const Levels nextLevels = session.engine.takeLevels();
        CHECK(loudest(next) > 0.01f);
        CHECK(nextLevels.tracks[0] > 0.01f);
        CHECK(nextLevels.tracks[15] == 0.0f);

        REQUIRE(session.engine.stop());
        session.renderSteps(1);
        CHECK(loudest(session.renderSteps(3)) == 0.0f);
    };

    SUBCASE("with the instrument kept, the note sounds") { play(false); }
    SUBCASE("with the instrument removed, the note is silent") { play(true); }
}
