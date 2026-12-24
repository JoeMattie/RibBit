#include "Checks.h"

#include "controls/ControlsArea.h"
#include "core/edit/SongCommands.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

struct RecordingRig : Rig {
    RecordingRig()
    {
        const auto place = layout::areaBounds().controls;
        area.setSize(place.getWidth(), place.getHeight());
    }

    void record()
    {
        workspace.setRecordOn(true);
        workspace.togglePlay();
        run(100);
        REQUIRE(workspace.isRecording());
    }

    /// Whether the button lit up has this name.
    bool shows(const juce::String& title) { return find(area, title).getToggleState(); }

    Workspace& workspace = app.workspace;
    ControlsArea area{app};
};

} // namespace

TEST_CASE("recording runs only while the song plays with Record and Write on, whichever comes last")
{
    for (const int last : {0, 1, 2}) {
        CAPTURE(last);
        RecordingRig rig;
        rig.workspace.setWriting(false);
        const std::array<std::function<void()>, 3> turnOn{
            [&] { rig.workspace.setRecordOn(true); },
            [&] { rig.workspace.setWriting(true); },
            [&] { rig.workspace.togglePlay(); },
        };
        for (std::size_t each = 1; each <= turnOn.size(); ++each) {
            CHECK_FALSE(rig.workspace.isRecording());
            turnOn[(static_cast<std::size_t>(last) + each) % turnOn.size()]();
        }
        CHECK(rig.workspace.isRecording());
    }
}

TEST_CASE("turning off Record or Write ends the recording and the song plays on")
{
    for (const bool useWrite : {false, true}) {
        CAPTURE(useWrite);
        RecordingRig rig;
        rig.record();
        useWrite ? rig.workspace.setWriting(false) : rig.workspace.setRecordOn(false);
        CHECK_FALSE(rig.workspace.isRecording());
        CHECK(rig.workspace.isPlaying());
    }
}

TEST_CASE("the button says whether it records or only waits, and stays on after stop")
{
    RecordingRig rig;
    CHECK_FALSE(rig.shows("Record"));
    click(rig.area, "Record");
    CHECK_FALSE(rig.workspace.isPlaying());
    CHECK(rig.shows("Record: ready"));
    checkButtons(rig.area);

    click(rig.area, "Play");
    CHECK(rig.shows("Recording"));
    checkButtons(rig.area);

    click(rig.area, "Stop");
    CHECK(rig.shows("Record: ready"));
    rig.workspace.setWriting(false);
    CHECK(rig.shows("Record: ready, but Write is off"));
    click(rig.area, "Record: ready, but Write is off");
    CHECK_FALSE(rig.shows("Record"));
}

TEST_CASE("Record says so when Write is off")
{
    RecordingRig rig;
    const Ear ear(rig.workspace);
    rig.workspace.setRecordOn(true);
    CHECK(ear.message.isEmpty());

    rig.workspace.setRecordOn(false);
    rig.workspace.setWriting(false);
    rig.workspace.setRecordOn(true);
    CHECK(ear.message.contains("turn on Write"));
}

TEST_CASE("while recording, the cursor follows the playhead along its track")
{
    RecordingRig rig;
    rig.workspace.tapSlot({3, 20});
    rig.record();
    CHECK(rig.workspace.cursor() == SlotPosition{3, 0});
    rig.playStepByStep(5);
    CHECK(rig.workspace.cursor() == SlotPosition{3, 5});
    CHECK(rig.workspace.selection() == SlotRect::single({3, 5}));

    // On another track it goes on from there.
    rig.workspace.tapSlot({6, 1});
    rig.playStepByStep(2);
    CHECK(rig.workspace.cursor() == SlotPosition{6, 7});

    rig.workspace.setRecordOn(false);
    rig.playStepByStep(2);
    CHECK(rig.workspace.cursor() == SlotPosition{6, 7});
}

TEST_CASE("while recording, the cursor waits for a finger on the grid")
{
    RecordingRig rig;
    rig.record();
    rig.workspace.setDragging(true);
    rig.workspace.select({.track = 1, .step = 10, .tracks = 2, .steps = 4});
    rig.playStepByStep(3);
    CHECK(rig.workspace.selection() == SlotRect{.track = 1, .step = 10, .tracks = 2, .steps = 4});
    rig.workspace.setDragging(false);
    CHECK(rig.workspace.cursor() == SlotPosition{1, 3});
}

TEST_CASE("while recording, neither the playhead nor the slider changes the loudness of old notes")
{
    RecordingRig rig;
    rig.put(0, 1, noteWith(60, 40));
    rig.workspace.setVelocity(Velocity(90));
    rig.record();
    rig.playStepByStep(1);
    REQUIRE(rig.workspace.cursor() == SlotPosition{0, 1});
    CHECK(rig.workspace.velocity() == Velocity(90));

    rig.workspace.setVelocity(Velocity(70));
    CHECK(rig.workspace.velocity() == Velocity(70));
    CHECK(rig.noteAt(0, 1)->velocity == Velocity(40));
}

TEST_CASE("while recording, a key sounds and is not also written at the cursor")
{
    RecordingRig rig;
    rig.record();
    const Song before = rig.app.editor.song();
    const Press press = rig.workspace.pressKey(Pitch(60));
    CHECK(rig.run(1000) > 0.0001f);
    rig.workspace.letGo(press);
    CHECK(rig.app.editor.song() == before);

    rig.workspace.setRecordOn(false);
    const SlotPosition cursor = rig.workspace.cursor();
    rig.workspace.letGo(rig.workspace.pressKey(Pitch(62)));
    CHECK(*rig.noteAt(cursor.track, cursor.step) == noteWith(62));
}

TEST_CASE("starting to record, and each key after that, brings the pattern that plays on screen")
{
    RecordingRig rig;
    rig.openTwoPatterns();
    rig.workspace.setLooping(true);
    rig.workspace.togglePlay();
    rig.run(100);
    rig.workspace.showPattern(PatternId{2}, 1);
    rig.workspace.setRecordOn(true);
    CHECK(rig.workspace.shownPatternId() == PatternId{1});

    rig.workspace.showPattern(PatternId{2}, 1);
    rig.playStepByStep(1);
    CHECK(rig.workspace.shownPatternId() == PatternId{2}); // Another one can still be looked at.
    rig.workspace.letGo(rig.workspace.pressKey(Pitch(60)));
    CHECK(rig.workspace.shownPatternId() == PatternId{1});
}

TEST_CASE("everything during a take is one undo step, and what comes after it is another")
{
    RecordingRig rig;
    const Song before = rig.app.editor.song();
    rig.record();
    rig.workspace.enterNote(Pitch(60));
    rig.playStepByStep(2);
    rig.workspace.enterNote(Pitch(62));
    rig.workspace.togglePlay();
    rig.run(100);
    rig.waitForTimers();
    const Song recorded = rig.app.editor.song();
    REQUIRE(recorded != before);

    rig.workspace.enterStop();
    rig.workspace.undo();
    CHECK(rig.app.editor.song() == recorded);
    rig.workspace.undo();
    CHECK(rig.app.editor.song() == before);
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("undo while recording takes back all of the take so far, and a new one begins")
{
    RecordingRig rig;
    const Song before = rig.app.editor.song();
    rig.record();
    rig.workspace.enterNote(Pitch(60));
    rig.playStepByStep(1);
    rig.workspace.enterNote(Pitch(62));
    rig.workspace.undo();
    CHECK(rig.app.editor.song() == before);
    CHECK(rig.workspace.isRecording());

    rig.workspace.enterNote(Pitch(64));
    rig.playStepByStep(1);
    rig.workspace.enterNote(Pitch(65));
    rig.workspace.undo();
    CHECK(rig.app.editor.song() == before);
}

TEST_CASE("a take ends without a sound device as well")
{
    RecordingRig rig;
    rig.workspace.setRecordOn(true);
    rig.workspace.togglePlay();
    rig.workspace.enterNote(Pitch(60));
    rig.workspace.setRecordOn(false);
    rig.waitForTimers(600);

    const Song recorded = rig.app.editor.song();
    rig.workspace.enterStop();
    rig.workspace.undo();
    CHECK(rig.app.editor.song() == recorded);
}

TEST_CASE("opening a song ends the take, and nothing of it reaches the new song")
{
    RecordingRig rig;
    rig.record();
    rig.workspace.enterNote(Pitch(60));
    REQUIRE(rig.workspace.openSong(makeNewSong()).ok());
    rig.run(100);
    rig.waitForTimers();
    CHECK(rig.app.editor.song() == makeNewSong());
    CHECK_FALSE(rig.app.editor.canUndo());
    CHECK(rig.workspace.isRecordOn());

    rig.workspace.enterNote(Pitch(62));
    rig.workspace.enterStop();
    rig.workspace.undo();
    CHECK(*rig.noteAt(0, 0) == noteWith(62)); // Edits are single steps again.
}
