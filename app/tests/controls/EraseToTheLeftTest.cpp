#include "WritingRig.h"

#include "core/edit/SongCommands.h"

#include <functional>
#include <string>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

const Note note{.pitch = Pitch(60)};

/// Steps 1 to 8 of tracks 1 to 4 are full, and steps 5 to 8 of tracks 1 to 3 are selected.
struct EraseRig : WritingRig {
    explicit EraseRig(bool withAutoStep = false) : WritingRig(withAutoStep)
    {
        for (int track = 0; track < 4; ++track)
            for (int step = 0; step < 8; ++step)
                put(track, step, note);
        workspace.select(block);
        start = app.editor.song();
        stepsAtStart = undoSteps();
    }

    int undoSteps()
    {
        int steps = 0;
        for (; app.editor.canUndo(); ++steps)
            app.editor.undo();
        for (int step = 0; step < steps; ++step)
            app.editor.redo();
        return steps;
    }
    int newSteps() { return undoSteps() - stepsAtStart; }

    static SlotRect column(int step) { return {.track = 0, .step = step - 1, .tracks = 3, .steps = 1}; }
    /// The song at the start without these steps on the three tracks. Steps count from 1.
    Song without(const std::vector<int>& steps) const
    {
        Song song = start;
        for (const int step : steps)
            for (int track = 0; track < 3; ++track)
                song.findPattern(*song.order.at(0).at(0))->at({track, step - 1}) = Empty{};
        return song;
    }

    static constexpr SlotRect block{.track = 0, .step = 4, .tracks = 3, .steps = 4};
    Workspace& workspace = app.workspace;
    Song start;
    int stepsAtStart = 0;
};

} // namespace

TEST_CASE("Backspace erases the step to the left of the selection on its tracks, and selects only that")
{
    EraseRig rig;
    for (const int step : {4, 3, 2, 1}) {
        CAPTURE(step);
        rig.workspace.eraseToTheLeft();
        std::vector<int> erased;
        for (int one = 4; one >= step; --one)
            erased.push_back(one);
        CHECK(rig.app.editor.song() == rig.without(erased));
        CHECK(rig.workspace.selection() == rig.column(step));
        CHECK(rig.workspace.cursor() == SlotPosition{0, step - 1});
        CHECK(rig.newSteps() == static_cast<int>(erased.size()));
    }
    for (int again = 0; again < 3; ++again) { // At the first step, it never goes round.
        rig.workspace.eraseToTheLeft();
        CHECK(rig.app.editor.song() == rig.without({1, 2, 3, 4}));
        CHECK(rig.workspace.selection() == rig.column(1));
        CHECK(rig.newSteps() == 4);
    }
}

TEST_CASE("Backspace does nothing with a whole track, a whole pattern, or the first step")
{
    for (const auto& selected : {SlotRect::wholeTrack(2), SlotRect::wholeGrid(), SlotRect::single({1, 0})}) {
        EraseRig rig;
        rig.workspace.select(selected);
        rig.workspace.eraseToTheLeft();
        CHECK(rig.app.editor.song() == rig.start);
        CHECK(rig.workspace.selection() == selected);
    }
}

TEST_CASE("a stop and an END mark go like a note, and what is empty is only passed over")
{
    WritingRig rig(false);
    rig.put(0, 0, note);
    rig.put(0, 2, Stop{});
    rig.put(0, 3, PatternBreak{});
    rig.cursorOn(1, 6);
    const std::vector<std::pair<std::string, int>> after{{"1:5", 0}, {"1:4", 1}, {"1:3", 1}, {"1:2", 0}, {"1:1", 1}};
    for (const auto& [cursor, steps] : after) {
        CAPTURE(cursor);
        const auto before = rig.app.editor.undoStepNumber();
        rig.app.workspace.eraseToTheLeft();
        CHECK(rig.cursor() == cursor);
        CHECK(rig.slotsOn(rig.app.workspace.cursor().step + 1) == "- - - -");
        CHECK((rig.app.editor.undoStepNumber() != before) == (steps == 1));
    }
}

TEST_CASE("each Undo of Backspace puts back one step and what was selected before it, and each Redo goes the other way")
{
    EraseRig rig;
    for (int press = 0; press < 3; ++press)
        rig.workspace.eraseToTheLeft();
    for (int round = 0; round < 2; ++round) {
        rig.workspace.undo();
        CHECK(rig.app.editor.song() == rig.without({3, 4}));
        CHECK(rig.workspace.selection() == rig.column(3));
        rig.workspace.undo();
        CHECK(rig.app.editor.song() == rig.without({4}));
        CHECK(rig.workspace.selection() == rig.column(4));
        rig.workspace.undo();
        CHECK(rig.app.editor.song() == rig.start);
        CHECK(rig.workspace.selection() == rig.block);
        CHECK(rig.workspace.cursor() == SlotPosition{0, 4});
        for (const int step : {4, 3, 2}) {
            rig.workspace.redo();
            CHECK(rig.workspace.selection() == rig.column(step));
        }
        CHECK(rig.app.editor.song() == rig.without({2, 3, 4}));
    }
}

TEST_CASE("going on over empty steps does not count as another selection for Undo and Redo of Backspace")
{
    WritingRig rig(false);
    auto& workspace = rig.app.workspace;
    for (const int step : {1, 3}) // Counted from 0, so these are steps 2 and 4.
        for (const int track : {0, 1})
            rig.put(track, step, note);
    const SlotRect block = SlotRect::spanning({0, 4}, {1, 7});
    const auto column = [](int step) { return SlotRect::spanning({0, step - 1}, {1, step - 1}); };
    workspace.select(block);
    for (int press = 0; press < 4; ++press)
        workspace.eraseToTheLeft(); // Step 4 goes, 3 is empty, 2 goes, and 1 is empty.
    REQUIRE(workspace.selection() == column(1));
    CHECK(rig.notesWritten() == 0);
    for (int round = 0; round < 2; ++round) {
        workspace.undo();
        CHECK(workspace.selection() == column(3));
        workspace.undo();
        CHECK(workspace.selection() == block);
        workspace.redo();
        CHECK(workspace.selection() == column(4));
        workspace.redo();
        CHECK(workspace.selection() == column(2));
    }
    CHECK(rig.notesWritten() == 0);
}

TEST_CASE("Undo and Redo of Backspace leave a selection that was made by hand since")
{
    EraseRig rig;
    const SlotRect byHand = SlotRect::spanning({2, 10}, {3, 12});
    rig.workspace.eraseToTheLeft();
    rig.workspace.select(byHand);
    rig.workspace.undo();
    CHECK(rig.app.editor.song() == rig.start);
    CHECK(rig.workspace.selection() == byHand);
    rig.workspace.redo();
    CHECK(rig.app.editor.song() == rig.without({4}));
    CHECK(rig.workspace.selection() == byHand);
}

TEST_CASE("other changes between two presses of Backspace do not keep Undo from the selection")
{
    EraseRig rig;
    rig.workspace.eraseToTheLeft();
    REQUIRE(rig.workspace.change(setTempo(Tempo{90})));
    rig.workspace.eraseToTheLeft();
    rig.workspace.undo();
    CHECK(rig.workspace.selection() == rig.column(4));
    rig.workspace.undo();
    CHECK(rig.app.editor.song().tempo == rig.start.tempo);
    CHECK(rig.workspace.selection() == rig.column(4));
    rig.workspace.undo();
    CHECK(rig.app.editor.song() == rig.start);
    CHECK(rig.workspace.selection() == rig.block);
}

TEST_CASE("Undo of Backspace in another column shows that column, and the selection there is as before")
{
    EraseRig rig;
    REQUIRE(rig.workspace.change(addColumn(1)));
    rig.workspace.showPlace(0);
    rig.workspace.select(rig.block);
    rig.workspace.eraseToTheLeft();
    rig.workspace.showPlace(1);
    rig.workspace.undo();
    CHECK(rig.workspace.shownPlace() == 0);
    CHECK(rig.workspace.selection() == rig.block);
}

TEST_CASE("Backspace after a chord takes all of it with Auto step, and what is before it without")
{
    for (const bool hasAutoStep : {true, false})
        for (const bool areKeysHeld : {true, false}) {
            CAPTURE(hasAutoStep);
            CAPTURE(areKeysHeld);
            WritingRig rig(hasAutoStep);
            for (const int track : {0, 1, 2, 3})
                rig.put(track, 3, note);
            rig.cursorOn(1, 5);
            rig.holdFingers(3);
            if (!areKeysHeld)
                rig.letGoOfFingers(3);
            rig.app.workspace.eraseToTheLeft();
            CHECK(rig.slotsOn(5) == (hasAutoStep ? "- - - -" : "C-1 E-1 G-1 -"));
            CHECK(rig.slotsOn(4) == (hasAutoStep ? "C-2 C-2 C-2 C-2" : "- - - C-2"));
            CHECK(rig.cursor() == (hasAutoStep ? "1:5" : "1:4"));
            rig.letGoOfFingers(3);
            CHECK(rig.cursor() == (hasAutoStep ? "1:5" : "1:4")); // The chord was over.
            rig.app.workspace.undo();
            CHECK(rig.slotsOn(5) == "C-1 E-1 G-1 -");
            CHECK(rig.slotsOn(4) == "C-2 C-2 C-2 C-2");
            CHECK(rig.app.workspace.selection() == SlotRect{0, hasAutoStep ? 5 : 4, 3, 1});
        }
}

TEST_CASE("after a chord that goes round, Backspace leaves the cursor on the track of its lowest note")
{
    WritingRig rig;
    rig.cursorOn(3, 5);
    rig.holdFingers(3);
    rig.letGoOfFingers(3);
    rig.app.workspace.eraseToTheLeft();
    CHECK(rig.slotsOn(5) == "- - - -");
    CHECK(rig.cursor() == "3:5");
    rig.holdFingers(3);
    CHECK(rig.slotsOn(5) == "G-1 - C-1 E-1");
    rig.letGoOfFingers(3);
}

TEST_CASE("after a note on the last step, Auto step is on the first step again, and Backspace does nothing there")
{
    WritingRig rig;
    rig.cursorOn(1, 32);
    rig.touch(1, 48);
    rig.lift(1);
    REQUIRE(rig.cursor() == "1:1");
    rig.app.workspace.eraseToTheLeft();
    CHECK(rig.cursor() == "1:1");
    CHECK(rig.slotsOn(32) == "C-1 - - -");
}

TEST_CASE("the song plays on while Backspace erases")
{
    EraseRig rig;
    rig.workspace.togglePlay();
    rig.runSteps(1);
    rig.workspace.eraseToTheLeft();
    rig.workspace.undo();
    CHECK(rig.workspace.isPlaying());
}

namespace {

/// Moves the time by hand, and counts how often it is told that something was erased.
struct RedRig : EraseRig, Workspace::Listener {
    RedRig() { workspace.addListener(this); }
    ~RedRig() override { workspace.removeListener(this); }
    void erased() override { ++timesErased; }
    void wait(int milliseconds) { clock += std::chrono::milliseconds{milliseconds}; }
    float red() const { return workspace.redness(); }

    int timesErased = 0;
};

} // namespace

TEST_CASE("the frame is red for 0.2 seconds after Backspace, Delete and Clear, and green again after a second")
{
    for (const bool isBackspace : {true, false}) {
        CAPTURE(isBackspace);
        RedRig rig;
        CHECK(rig.red() == 0);
        isBackspace ? rig.workspace.eraseToTheLeft() : rig.workspace.clear();
        CHECK(rig.workspace.selection() == (isBackspace ? rig.column(4) : rig.block));
        CHECK(rig.timesErased == 1);
        CHECK(rig.red() == 1);
        rig.wait(200);
        CHECK(rig.red() == 1);
        rig.wait(400);
        CHECK(rig.red() == doctest::Approx(0.5));
        rig.wait(399);
        CHECK(rig.red() > 0);
        rig.wait(1);
        CHECK(rig.red() == 0);
    }
}

TEST_CASE("each step that Backspace erases makes the frame red anew, and an empty one leaves the rest of the time")
{
    RedRig rig;
    rig.workspace.select(rig.column(3));
    rig.workspace.clear();
    rig.workspace.select(rig.block);
    rig.workspace.eraseToTheLeft(); // Step 4.
    rig.wait(600);
    REQUIRE(rig.red() == doctest::Approx(0.5));
    rig.workspace.eraseToTheLeft(); // Step 3 is empty.
    CHECK(rig.workspace.selection() == rig.column(3));
    CHECK(rig.red() == doctest::Approx(0.5));
    rig.workspace.eraseToTheLeft(); // Step 2.
    CHECK(rig.red() == 1);
    CHECK(rig.timesErased == 3);
    rig.wait(1000);
    rig.workspace.eraseToTheLeft();
    rig.wait(2000);
    rig.workspace.eraseToTheLeft(); // At the first step already.
    CHECK(rig.red() == 0);
}

TEST_CASE("what erases nothing, and Cut, leave the frame green")
{
    RedRig rig;
    rig.workspace.cut();
    CHECK(rig.red() == 0);
    rig.workspace.clear(); // Nothing is there any more.
    CHECK(rig.red() == 0);
    rig.workspace.select(SlotRect::single({10, 10}));
    rig.workspace.eraseToTheLeft();
    CHECK(rig.red() == 0);
    CHECK(rig.timesErased == 0);
}

TEST_CASE("anything else that happens after erasing makes the frame green at once")
{
    const std::vector<std::pair<const char*, std::function<void(RedRig&)>>> events{
        {"another selection", [](auto& rig) { rig.workspace.select(SlotRect::single({5, 5})); }},
        {"Step", [](auto& rig) { rig.workspace.stepForward(); }},
        {"Undo", [](auto& rig) { rig.workspace.undo(); }},
        {"a new note", [](auto& rig) { rig.touch(1, 48); }},
        {"Stop note", [](auto& rig) { rig.workspace.enterStop(); }}};
    for (const auto& [name, happens] : events) {
        CAPTURE(name);
        RedRig rig;
        rig.workspace.eraseToTheLeft();
        REQUIRE(rig.red() == 1);
        happens(rig);
        CHECK(rig.red() == 0);
    }
}
