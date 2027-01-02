// Velocity shows the note at the cursor as soon as that is another one, whatever has led to it. While somebody types or
// records notes, it stays at the number for the next ones.

#include "RecordingRig.h"

#include "controls/ControlsArea.h"
#include "songs/Arranger.h"
#include "core/edit/SongCommands.h"
#include "core/edit/TrackLockCommands.h"

#include <array>
#include <chrono>
#include <functional>
#include <string_view>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr int atStart = 100, onTheWay = 64, atTheEnd = 30; // The velocities of three notes.
constexpr SlotPosition start{0, 4}, next{0, 5};

/// Two columns with a pattern in each row, and the cursor on a note.
struct VelocityRig : Rig {
    VelocityRig()
    {
        Song song = songWithFourPatterns();
        Column second;
        for (int row = 0; row < rowCount; ++row) {
            const PatternId pattern = patternWithNumber(rowCount + row);
            song.patterns.push_back({.id = pattern});
            second.at(row) = pattern;
        }
        song.order.push_back(second);
        REQUIRE(workspace.openSong(song).ok());
        deliverChanges();
    }

    void putIn(int place, SlotPosition slot, const Slot& contents)
    {
        REQUIRE(app.editor.apply(setSlot(place, slot, contents)).ok());
        deliverChanges();
    }
    void goToStart()
    {
        putIn(0, start, noteWith(60, atStart));
        workspace.tapSlot(start);
        REQUIRE(shown() == atStart);
    }
    void replaceNoteAtStart(const Slot& contents) { REQUIRE(workspace.change(setSlot(0, start, contents))); }

    /// The number on the page.
    int shown() { return find<juce::Label>(area, "Velocity number").getText().getIntValue(); }

    Workspace& workspace = app.workspace;
    ControlsArea area{app};
};

/// From the note at the start to a slot that holds this by then.
struct Way {
    std::string_view name;
    std::function<void(VelocityRig&, const Slot& end)> go;
};

const std::vector<Way> ways{
    {"a step",
     [](VelocityRig& rig, const Slot& end) {
         rig.putIn(0, next, end);
         rig.goToStart();
         rig.workspace.stepForward();
     }},
    {"a box",
     [](VelocityRig& rig, const Slot& end) {
         rig.putIn(0, next, end);
         rig.goToStart();
         rig.workspace.select(SlotRect::spanning(next, {2, 9}));
     }},
    {"Paste, which moves the cursor on",
     [](VelocityRig& rig, const Slot& end) {
         rig.putIn(0, next, end);
         rig.putIn(0, {3, 0}, noteWith(60, onTheWay));
         rig.workspace.tapSlot({3, 0});
         rig.workspace.copy();
         rig.goToStart();
         rig.workspace.paste();
         REQUIRE(rig.workspace.cursor() == next);
     }},
    {"another pattern in the same row",
     [](VelocityRig& rig, const Slot& end) {
         rig.putIn(1, start, end);
         rig.goToStart();
         rig.workspace.goToSlot({1, 0});
     }},
    {"a pattern in another row of another column",
     [](VelocityRig& rig, const Slot& end) {
         rig.putIn(1, start, end);
         rig.putIn(1, {2 * tracksInPattern, start.step}, noteWith(60, onTheWay));
         rig.goToStart();
         rig.workspace.goToSlot({1, 2});
     }},
    {"another column",
     [](VelocityRig& rig, const Slot& end) {
         rig.putIn(1, start, end);
         rig.goToStart();
         rig.workspace.goToPlace(1);
     }},
    {"a column that is taken out",
     [](VelocityRig& rig, const Slot& end) {
         rig.putIn(1, start, end);
         rig.goToStart();
         rig.removePlace(0);
     }},
    {"the music, which comes to the next column",
     [](VelocityRig& rig, const Slot& end) {
         rig.putIn(0, {trackCount - 1, 6}, PatternBreak{});
         rig.putIn(1, start, end);
         rig.goToStart();
         rig.workspace.togglePlay();
         rig.playStepByStep(8);
         REQUIRE(rig.workspace.shownPlace() == 1);
     }},
    {"Undo",
     [](VelocityRig& rig, const Slot& end) {
         rig.putIn(0, start, end);
         rig.workspace.tapSlot(start);
         rig.replaceNoteAtStart(noteWith(60, atStart));
         REQUIRE(rig.shown() == atStart);
         rig.workspace.undo();
     }},
    {"Redo",
     [](VelocityRig& rig, const Slot& end) {
         rig.goToStart();
         rig.replaceNoteAtStart(end);
         rig.workspace.undo();
         REQUIRE(rig.shown() == atStart);
         rig.workspace.redo();
     }},
    {"Rotate",
     [](VelocityRig& rig, const Slot& end) {
         rig.putIn(0, next, end);
         rig.goToStart();
         rig.workspace.select(SlotRect::spanning(start, next));
         rig.workspace.rotate(1);
     }},
    {"Clone, whose copy begins with another step than that of the cursor",
     [](VelocityRig& rig, const Slot& end) {
         rig.putIn(0, {start.track, 0}, end);
         rig.goToStart();
         rig.workspace.selectTrack();
         rig.workspace.pressClone();
         rig.workspace.placeCloneBeside({.tracks = 1});
         REQUIRE(rig.workspace.cursor() == SlotPosition{start.track + 1, 0});
     }},
    {"a block that is dropped",
     [](VelocityRig& rig, const Slot& end) {
         rig.putIn(0, {start.track, 0}, end);
         rig.goToStart();
         rig.workspace.selectTrack();
         rig.workspace.dropSelection({.tracks = 1}, DragAction::copy);
         REQUIRE(rig.workspace.cursor() == SlotPosition{start.track + 1, 0});
     }},
    {"another instrument with Track Lock",
     [](VelocityRig& rig, const Slot& end) {
         REQUIRE(rig.workspace.change(switchTrackLockOn(makeNewSong().instruments.front())));
         rig.putIn(0, {2, start.step}, end);
         rig.goToStart();
         rig.workspace.setInstrument(InstrumentNumber{3});
         REQUIRE(rig.workspace.cursor() == SlotPosition{2, start.step});
     }},
    {"a song that is opened",
     [](VelocityRig& rig, const Slot& end) {
         Song song = songWithFourPatterns();
         slotIn(song, 0, {}) = end;
         slotIn(song, 0, start) = noteWith(60, onTheWay);
         rig.goToStart();
         REQUIRE(rig.workspace.openSong(song).ok());
     }},
};

} // namespace

TEST_CASE("selecting another pattern row leaves Velocity on the selected note")
{
    VelocityRig rig;
    rig.putIn(0, {tracksInPattern, start.step}, noteWith(60, atTheEnd));
    rig.goToStart();
    rig.workspace.goToSlot({0, 1});
    CHECK(rig.shown() == atStart);
}

TEST_CASE("Velocity shows the note at the cursor whenever that is another one, and stays as it is on any other slot")
{
    for (const auto& [name, go] : ways)
        for (const Slot& end : {Slot{noteWith(62, atTheEnd)}, Slot{Empty{}}, Slot{Stop{}}}) {
            CAPTURE(name);
            CAPTURE(end.index());
            VelocityRig rig;
            go(rig, end);
            const auto note = rig.workspace.noteAtCursor();
            REQUIRE(rig.workspace.shownSlot(rig.workspace.cursor()).index() == end.index());
            REQUIRE((!note || note->velocity == Velocity{atTheEnd}));
            CHECK(rig.shown() == (note ? atTheEnd : atStart));
            CHECK(rig.workspace.velocity() == Velocity{rig.shown()});
        }
}

TEST_CASE("Velocity shows the note at the cursor in the other one of two songs, or else the number of that song")
{
    for (const bool hasNote : {true, false}) {
        CAPTURE(hasNote);
        VelocityRig rig;
        Song song = songWithFourPatterns();
        if (hasNote)
            slotIn(song, 0, start) = noteWith(62, atTheEnd);
        SongAside other{song};
        rig.goToStart();
        rig.workspace.swapSong(other);
        CHECK(rig.shown() == (hasNote ? atTheEnd : Velocity::highest));
        rig.workspace.swapSong(other);
        CHECK(rig.shown() == atStart);
    }
}

TEST_CASE("a stop that is moved over a note with Shift and the arrows leaves Velocity as it is")
{
    VelocityRig rig;
    rig.goToStart();
    rig.putIn(0, next, noteWith(62, onTheWay));
    rig.replaceNoteAtStart(Stop{});
    for (int step = 0; step < 3; ++step) {
        rig.workspace.carrySelection({.steps = 1});
        CHECK(rig.shown() == atStart);
    }
    REQUIRE(rig.noteAt(next.track, next.step));
}

TEST_CASE("typing over old notes with Auto step on and Stop note leave Velocity at the number that was chosen")
{
    constexpr int old = 100, chosen = 60, ofHit = 90;
    constexpr std::array pitches{48, 52, 55};
    const auto count = static_cast<int>(pitches.size());
    enum class Hand { liftsBetween, overlaps, slides, playsMidi };
    for (const auto hand : {Hand::liftsBetween, Hand::overlaps, Hand::slides, Hand::playsMidi}) {
        CAPTURE(static_cast<int>(hand));
        MidiRig rig;
        auto& workspace = rig.app.workspace;
        for (int step = 0; step < count + 3; ++step)
            rig.put(0, step, noteWith(40, old));
        rig.cursorOn(1, 1);
        workspace.setVelocity(Velocity{chosen});

        for (int key = 0; key < count; ++key) {
            const int pitch = pitches.at(static_cast<std::size_t>(key));
            rig.clock += std::chrono::milliseconds{200};
            if (hand == Hand::playsMidi) {
                rig.hit(pitch, ofHit);
                rig.letGoOfKey(pitch);
            } else if (hand == Hand::slides) {
                rig.touch(1, pitch);
            } else {
                rig.touch(key + 1, pitch);
                rig.clock += std::chrono::milliseconds{30};
                if (const int goesUp = hand == Hand::overlaps ? key : key + 1; goesUp > 0)
                    rig.lift(goesUp);
            }
            CHECK(workspace.velocity() == Velocity{chosen});
        }
        rig.letGoOfFingers(count);
        CHECK(rig.cursor() == "1:4");
        for (int step = 0; step < count; ++step)
            CHECK(rig.noteAt(0, step)->velocity == Velocity{hand == Hand::playsMidi ? ofHit : chosen});

        workspace.enterStop();
        REQUIRE(workspace.noteAtCursor() == noteWith(40, old));
        CHECK(workspace.velocity() == Velocity{chosen});
        REQUIRE(workspace.change(setTempo(Tempo{133})));
        CHECK(workspace.velocity() == Velocity{chosen});
        workspace.stepForward(); // Not typing any more.
        CHECK(workspace.velocity() == Velocity{old});
    }
}

TEST_CASE("after a recording, Velocity stays at the number that was chosen until the cursor goes to another note")
{
    RecordingRig rig(8);
    auto& workspace = rig.app.workspace;
    for (int step = 0; step < 8; ++step)
        rig.put(0, step, oldNote);
    rig.play();
    rig.goTo(260);
    workspace.setVelocity(Velocity{50});
    rig.press(Keys::screen);
    rig.goTo(360);
    rig.letGo(Keys::screen);
    rig.goTo(700);
    workspace.togglePlay();
    REQUIRE(workspace.noteAtCursor() == oldNote);
    CHECK(workspace.velocity() == Velocity{50});
    workspace.stepForward();
    REQUIRE(workspace.noteAtCursor() == oldNote);
    CHECK(workspace.velocity() == oldNote.velocity);
}

TEST_CASE("Moving the shown column skips the velocity of the column on the way")
{
    VelocityRig rig;
    rig.putIn(1, start, noteWith(60, 100));
    rig.workspace.tapSlot(start);
    rig.workspace.setVelocity(Velocity{60});
    songs::Arranger arranger{rig.app};
    SUBCASE("drag the column number")
    {
        REQUIRE(arranger.moveColumn(0, 1));
    }
    SUBCASE("drag every pattern in the column")
    {
        REQUIRE(arranger.dropBlock({{0, 0}, 0, rowCount - 1}, {{2, 0}, true}, std::nullopt));
    }
    CHECK(rig.workspace.shownPlace() == 1);
    CHECK(rig.workspace.velocity() == Velocity{60});
}

TEST_CASE("Browsing another pattern while recording keeps the chosen velocity")
{
    RecordingRig rig;
    auto& workspace = rig.app.workspace;
    REQUIRE(workspace.change(addColumn(1)));
    for (int step = 0; step < 8; ++step)
        REQUIRE(workspace.change(setSlot(1, {0, step}, noteWith(60, 100))));
    rig.play();
    rig.goTo(260);
    REQUIRE(workspace.isRecording());
    workspace.setVelocity(Velocity{50});
    workspace.selectInOrder(1, 0);
    CHECK(workspace.velocity() == Velocity{50});
}

TEST_CASE("Glide on the old note reached by Auto step keeps the chosen velocity")
{
    MidiRig rig;
    auto& workspace = rig.app.workspace;
    rig.put(0, 1, noteWith(40, 100));
    rig.cursorOn(1, 1);
    workspace.setVelocity(Velocity{60});
    rig.touch(1, 48);
    rig.lift(1);
    REQUIRE(workspace.velocity() == Velocity{60});
    REQUIRE(workspace.noteAtCursor() == noteWith(40, 100));
    workspace.setGlideAtCursor(true);
    CHECK(workspace.velocity() == Velocity{60});
}
