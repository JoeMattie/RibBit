#include "Rig.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
constexpr PatternId first{1};
constexpr PatternId second{2};
constexpr float silent = 0.0001f;
} // namespace

TEST_CASE("play starts at the beginning of the pattern on screen, and stop keeps the place")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    workspace.togglePlay();
    CHECK(workspace.isPlaying());
    rig.runSteps(5);
    rig.run(100);
    CHECK(workspace.playhead().step == 5);
    workspace.togglePlay();
    CHECK_FALSE(workspace.isPlaying());
    rig.runSteps(3);
    CHECK(workspace.playhead().step == 5);

    workspace.togglePlay();
    rig.run(100);
    CHECK(workspace.playhead().step == 0);
}

TEST_CASE("with the toggle off, play carries on from the step where it stopped")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.app.toggles.set(Toggle::playFromPatternStart, false);
    workspace.togglePlay();
    rig.runSteps(5);
    rig.run(100);
    workspace.togglePlay();
    rig.run(100);
    workspace.togglePlay();
    rig.run(100);
    CHECK(workspace.playhead().step == 5);
}

TEST_CASE("play starts at step 1 when a break was put before the place where it stopped")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.app.toggles.set(Toggle::playFromPatternStart, false);
    workspace.togglePlay();
    rig.runSteps(5);
    rig.run(100);
    workspace.togglePlay();
    rig.run(100);
    rig.put(7, 3, PatternBreak{});
    workspace.togglePlay();
    rig.run(100);
    CHECK(workspace.playhead().step == 0);
}

TEST_CASE("back to start goes to the first pattern, also while playing")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.openTwoPatterns();
    workspace.showPattern(second, 1);
    workspace.togglePlay();
    rig.runSteps(3);
    CHECK(workspace.playhead().pattern == second);
    workspace.backToStart();
    CHECK(workspace.shownPatternId() == first);
    rig.runSteps(1);
    CHECK(workspace.isPlaying());
    CHECK(workspace.shownPatternId() == first);
    CHECK(workspace.playhead() == PlayPosition{first, 0, 0});
}

TEST_CASE("back to start while playing does not cut off a key that is held")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.openTwoPatterns();
    workspace.setWriting(false);
    workspace.showPattern(second, 1);
    workspace.togglePlay();
    rig.runSteps(3);
    const Press key = workspace.pressKey(Pitch(60));
    CHECK(rig.run(1000) > silent);
    workspace.backToStart();
    for (int step = 0; step < 4; ++step) {
        rig.runSteps(1);
        CHECK(rig.run(100) > silent);
    }
    CHECK(workspace.playhead().pattern == first);
    workspace.letGo(key);
    rig.runSteps(1);
    CHECK(rig.run(100) < silent);
}

TEST_CASE("back to start while playing skips a first pattern without steps")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.openTwoPatterns();
    rig.put(0, 0, PatternBreak{});
    workspace.togglePlay();
    rig.runSteps(5);
    rig.run(100);
    workspace.backToStart();
    rig.runSteps(1);
    CHECK(workspace.playhead() == PlayPosition{second, 1, 0});
    CHECK(workspace.shownPatternId() == second);
}

TEST_CASE("the screen follows the song into the next pattern, and loop stays in one")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.openTwoPatterns();
    rig.put(0, 4, PatternBreak{});
    workspace.togglePlay();
    rig.runSteps(4);
    rig.run(100);
    CHECK(workspace.shownPatternId() == second);

    workspace.togglePlay();
    workspace.showPattern(first, 0);
    workspace.setLooping(true);
    workspace.togglePlay();
    rig.runSteps(9);
    CHECK(workspace.shownPatternId() == first);
    CHECK(workspace.isPlayheadShown());
}

TEST_CASE("another pattern can be looked at while the song plays")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.openTwoPatterns();
    workspace.togglePlay();
    rig.runSteps(1);
    workspace.showPattern(second, 1);
    rig.runSteps(2);
    CHECK(workspace.shownPatternId() == second);
    CHECK_FALSE(workspace.isPlayheadShown());
}

TEST_CASE("a pattern that is looked at stays on screen when an edit moves the one that plays")
{
    for (const int steps : {0, 1, 5}) {
        for (const std::vector<PatternId>& order : {std::vector{second, first}, std::vector{second}}) {
            INFO(steps, " steps, then an order of ", order.size());
            Rig rig;
            Workspace& workspace = rig.app.workspace;
            rig.openTwoPatterns();
            workspace.togglePlay();
            rig.runSteps(steps);
            rig.run(100);
            workspace.showPattern(second, 1);
            rig.setOrder(order);
            workspace.showPattern(second, 0);
            for (int step = 0; step < 3; ++step) {
                rig.runSteps(1);
                CHECK(workspace.playhead().pattern == first);
                CHECK(workspace.shownPatternId() == second);
            }
        }
    }
}

TEST_CASE("the screen follows a pattern that comes twice in a row, also when it has one step")
{
    for (const int steps : {1, 2, 5}) {
        INFO(steps);
        Rig rig;
        rig.openTwoPatterns();
        rig.put(0, steps, PatternBreak{});
        rig.setOrder({first, first, second});
        rig.app.workspace.togglePlay();
        rig.run(100);
        CHECK(rig.app.workspace.shownOrderIndex() == 0);
        rig.playStepByStep(steps);
        CHECK(rig.app.workspace.shownOrderIndex() == 1);
        CHECK(rig.app.workspace.isPlayheadShown());
        rig.playStepByStep(steps);
        CHECK(rig.app.workspace.shownPatternId() == second);
    }
}

TEST_CASE("after undoing a change of the order, the pattern that plays is still watched")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.openTwoPatterns();
    rig.setOrder({second, first});
    workspace.showPattern(first, 1);
    workspace.togglePlay();
    rig.playStepByStep(2);
    workspace.undo();
    CHECK(workspace.shownPatternId() == first);
    CHECK(workspace.shownOrderIndex() == 0);
    rig.playStepByStep(2);
    CHECK(workspace.isPlayheadShown());
    workspace.redo();
    CHECK(workspace.shownPatternId() == first);
    CHECK(workspace.shownOrderIndex() == 1);
}

TEST_CASE("after undoing a change of the order while stopped, the same place is shown")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.openTwoPatterns();
    rig.setOrder({second, first});
    workspace.showPattern(first, 1);
    workspace.undo();
    CHECK(workspace.shownPatternId() == second);
    CHECK(workspace.shownOrderIndex() == 1);
    workspace.redo();
    CHECK(workspace.shownPatternId() == first);
}

TEST_CASE("anyone can show the person a message")
{
    Rig rig;
    Ear ear(rig.app.workspace);
    rig.app.workspace.say("Select a group first.");
    CHECK(ear.message == "Select a group first.");
}

TEST_CASE("the pattern on screen holds still during a drag, and catches up afterwards")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.openTwoPatterns();
    rig.put(0, 2, PatternBreak{});
    workspace.togglePlay();
    rig.runSteps(1);
    workspace.setDragging(true);
    rig.runSteps(2);
    CHECK(workspace.playhead().pattern == second);
    CHECK(workspace.shownPatternId() == first);
    workspace.setDragging(false);
    CHECK(workspace.shownPatternId() == second);
}

TEST_CASE("play says so when there is nothing to play")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    Ear ear(workspace);
    rig.put(0, 0, PatternBreak{});
    workspace.togglePlay();
    CHECK_FALSE(workspace.isPlaying());
    CHECK(ear.message == "Nothing to play. There is a pattern break on step 1.");
    ear.message.clear();
    workspace.setLooping(true);
    workspace.togglePlay();
    CHECK(ear.message.isNotEmpty());
}

TEST_CASE("playback that runs out of steps stops, and says so")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    workspace.togglePlay();
    rig.runSteps(1);
    Ear ear(workspace);
    rig.put(0, 0, PatternBreak{});
    rig.runSteps(2);
    CHECK_FALSE(workspace.isPlaying());
    CHECK(ear.modeChanges == 1);
    CHECK(ear.message == "Nothing to play. There is a pattern break on step 1.");
}

TEST_CASE("the end of the song is noticed although a key was pressed just then, and is told once")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    workspace.setWriting(false); // So that the key only sounds and the break stays.
    workspace.togglePlay();
    rig.runSteps(1);
    Ear ear(workspace);
    rig.put(0, 0, PatternBreak{});
    rig.process(2 * Rig::framesPerStep);
    REQUIRE(rig.app.engine.playhead().state == PlayState::nothingToPlay);
    const Press press = workspace.pressKey(Pitch(60));
    rig.run(0); // A screen refresh before the engine has got to the key.
    workspace.letGo(press);
    rig.run(100);
    CHECK_FALSE(workspace.isPlaying());
    CHECK(ear.message == "Nothing to play. There is a pattern break on step 1.");
    ear.message.clear();
    rig.run(100);
    CHECK(ear.message.isEmpty());

    // The button now means Play again, and not Stop.
    rig.put(0, 0, Empty{});
    workspace.togglePlay();
    rig.run(100);
    CHECK(workspace.isPlaying());
    CHECK(rig.app.engine.playhead().state == PlayState::playing);
}

TEST_CASE("a song that ends as soon as it starts does not look as if it plays")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.put(0, 0, PatternBreak{});
    REQUIRE(rig.app.engine.play({PatternId{1}, 0, 0})); // The engine has said once that there is nothing.
    rig.run(100);
    REQUIRE(rig.app.heard.heard().state == PlayState::nothingToPlay);

    rig.put(0, 0, Empty{});
    workspace.togglePlay();
    rig.put(0, 0, PatternBreak{}); // Before the engine gets to Play. It says the same again.
    rig.run(100);
    CHECK_FALSE(workspace.isPlaying());
}

TEST_CASE("a button that the engine has no room for does nothing, and says so")
{
    Rig rig;
    rig.openTwoPatterns();
    rig.put(0, 1, PatternBreak{});
    Workspace& workspace = rig.app.workspace;
    const Ear ear(workspace);
    rig.fillQueue();
    workspace.setLooping(true);
    CHECK_FALSE(workspace.isLooping());
    CHECK(ear.message.startsWith("The sound is not responding"));
    workspace.togglePlay();
    CHECK_FALSE(workspace.isPlaying());

    rig.run(100);
    workspace.setLooping(true);
    workspace.togglePlay();
    rig.playStepByStep(3);
    CHECK(workspace.isLooping());
    CHECK(rig.app.engine.playhead().position.pattern == PatternId{1});
}

TEST_CASE("when the engine refuses play, held notes sound on until they are let go")
{
    for (const int room : {0, 1, 2}) {
        INFO("Room for ", room);
        Rig rig;
        Workspace& workspace = rig.app.workspace;
        const Ear ear(workspace);
        rig.put(3, 1, noteWith(60));
        rig.put(5, 1, noteWith(67));

        const Press press = workspace.pressStep(1);
        rig.run(1000);
        rig.fillQueue(room);
        workspace.togglePlay();
        CHECK_FALSE(workspace.isPlaying());
        CHECK(ear.message.startsWith("The sound is not responding"));
        rig.run(1000);
        Rig::waitForTimers(); // Nothing may be sent later either.
        rig.runSteps(8);
        rig.app.engine.takeLevels();
        rig.run(1000);
        const Levels levels = rig.app.engine.takeLevels();
        CHECK(levels.tracks[3] > silent);
        CHECK(levels.tracks[5] > silent);

        workspace.letGo(press);
        rig.runSteps(1);
        CHECK(rig.run(1000) < silent);
    }
}

TEST_CASE("play ends the notes of a held slot and a held step, when the engine has just enough room")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.put(3, 9, noteWith(60));
    rig.put(5, 8, noteWith(67));
    workspace.tapSlot({0, 7});
    workspace.hearSlot({3, 9});
    workspace.pressStep(1);
    CHECK(rig.run(1000) > silent);
    rig.fillQueue(3);
    workspace.togglePlay();
    CHECK(workspace.isPlaying());
    rig.runSteps(1);
    CHECK(rig.run(1000) < silent);
}

TEST_CASE("pressing play twice while the sound is held up leaves playback stopped")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    workspace.togglePlay();
    CHECK(workspace.isPlaying());
    workspace.togglePlay();
    CHECK_FALSE(workspace.isPlaying());
    rig.runSteps(2);
    CHECK(rig.app.engine.playhead().state == PlayState::stopped);
    CHECK_FALSE(workspace.isPlaying());
}

TEST_CASE("opening a song just after play leaves playback stopped, even when the sound is held up")
{
    Rig rig;
    rig.app.workspace.togglePlay();
    REQUIRE(rig.app.workspace.openSong(makeNewSong()).ok());
    rig.runSteps(2);
    CHECK(rig.app.engine.playhead().state == PlayState::stopped);
    CHECK_FALSE(rig.app.workspace.isPlaying());
}

TEST_CASE("a song is not opened while the engine refuses to stop, and starts stopped once it is")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.put(0, 0, noteWith(60));
    Song other = makeNewSong();
    other.name = "Other";
    other.patterns[0].at({0, 2}) = noteWith(72);
    workspace.togglePlay();
    rig.runSteps(1);

    rig.fillQueue();
    CHECK_FALSE(workspace.openSong(other).ok());
    CHECK(rig.app.editor.song().name != "Other");
    CHECK(rig.noteAt(0, 0));
    CHECK(workspace.isPlaying());
    rig.runSteps(1);
    CHECK(rig.app.engine.playhead().state == PlayState::playing);

    CHECK(workspace.openSong(other).ok());
    CHECK(rig.app.editor.song().name == "Other");
    CHECK_FALSE(workspace.isPlaying());
    rig.runSteps(1); // The old note fades out.
    CHECK(rig.run(4 * Rig::framesPerStep) < silent);
    CHECK(rig.app.engine.playhead().state == PlayState::stopped);
}

TEST_CASE("a damaged song does not end playback")
{
    Rig rig;
    rig.app.workspace.togglePlay();
    rig.runSteps(1);
    Song damaged = makeNewSong();
    damaged.order.clear();
    CHECK_FALSE(rig.app.workspace.openSong(damaged).ok());
    rig.runSteps(1);
    CHECK(rig.app.workspace.isPlaying());
    CHECK(rig.app.engine.playhead().state == PlayState::playing);
}

TEST_CASE("when the engine refuses stop, playback is still shown as playing")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    workspace.togglePlay();
    rig.runSteps(1);
    rig.fillQueue();
    workspace.togglePlay();
    CHECK(workspace.isPlaying());
    rig.runSteps(1);
    workspace.togglePlay();
    rig.run(100);
    CHECK_FALSE(workspace.isPlaying());
    CHECK(rig.app.engine.playhead().state == PlayState::stopped);
}

TEST_CASE("a tap halfway through a step lets the step end, then plays the tapped one")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.app.toggles.set(Toggle::tapMovesPlayhead, true);
    workspace.togglePlay();
    rig.runSteps(4);
    rig.run(Rig::framesPerStep / 2);
    REQUIRE(workspace.playhead().step == 4);
    workspace.tapSlot({0, 20});
    rig.run(Rig::framesPerStep / 2 - 100);
    CHECK(workspace.playhead().step == 4);
    rig.run(200);
    CHECK(workspace.playhead().step == 20);
}

TEST_CASE("a tap after the break moves only the cursor")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.app.toggles.set(Toggle::tapMovesPlayhead, true);
    rig.put(0, 8, PatternBreak{});
    workspace.togglePlay();
    rig.runSteps(2);
    rig.run(100);
    workspace.tapSlot({0, 12});
    CHECK(workspace.cursor() == SlotPosition{0, 12});
    rig.runSteps(1);
    CHECK(workspace.playhead().step == 3);
}

TEST_CASE("while stopped, a tap places the playhead only with the toggle on")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    workspace.tapSlot({0, 12});
    CHECK(workspace.playhead().step == 0);
    rig.app.toggles.set(Toggle::tapMovesPlayhead, true);
    rig.app.toggles.set(Toggle::playFromPatternStart, false);
    workspace.tapSlot({0, 12});
    CHECK(workspace.playhead().step == 12);
    workspace.togglePlay();
    rig.run(100);
    CHECK(workspace.playhead().step == 12);
}

TEST_CASE("a pressed note sounds until the finger lets go or begins to drag, and changes nothing")
{
    for (const bool drags : {false, true}) {
        Rig rig;
        Workspace& workspace = rig.app.workspace;
        rig.put(2, 6, noteWith(60, 90));
        workspace.select(SlotRect::spanning({0, 0}, {3, 8}));
        workspace.setDragging(true);
        workspace.hearSlot({2, 6});
        rig.runSteps(8); // Longer than a beat.
        CHECK(rig.run(1000) > silent);
        CHECK(workspace.selection() == SlotRect::spanning({0, 0}, {3, 8}));
        CHECK(workspace.velocity() == Velocity(127));
        if (drags)
            workspace.letGoOfNotes();
        else
            workspace.setDragging(false);
        rig.runSteps(1); // The fade-out.
        CHECK(rig.run(1000) < silent);
    }
}

TEST_CASE("a pressed note is silent with the toggle off, and the tap itself always is")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.put(2, 6, noteWith(60));
    workspace.tapSlot({2, 6});
    CHECK(rig.run(1000) < silent);
    rig.app.toggles.set(Toggle::hearTappedNote, false);
    workspace.hearSlot({2, 6});
    CHECK(rig.run(1000) < silent);
}

TEST_CASE("a step sounds until the button is let go, and is silent with the toggle off")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.put(2, 1, noteWith(60));
    rig.put(5, 1, noteWith(67));
    const Press press = workspace.pressStep(1);
    CHECK(workspace.cursor() == SlotPosition{0, 1});
    rig.runSteps(8);
    CHECK(rig.run(1000) > silent);
    workspace.letGo(press);
    rig.runSteps(1);
    CHECK(rig.run(1000) < silent);

    rig.app.toggles.set(Toggle::hearStep, false);
    workspace.tapSlot({0, 0});
    workspace.pressStep(1);
    CHECK(rig.run(1000) < silent);
    workspace.stepBack();
    workspace.stepForward();
    CHECK(rig.run(1000) < silent);
}

TEST_CASE("pressed notes are silent while the song plays")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.put(2, 30, noteWith(60));
    workspace.togglePlay();
    rig.runSteps(1);
    workspace.hearSlot({2, 30});
    CHECK(rig.run(1000) < silent);
}
