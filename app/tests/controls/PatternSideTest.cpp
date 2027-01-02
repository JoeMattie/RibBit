#include "Rig.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

const AutomationNote dull{.changes = {{"instrument.1.cutoff", 400.0}}};
const AutomationNote loud{.changes = {{"track.1.volume", 100.0}}, .glide = true};

/// Notes on the front and automation notes on the back, some in the same slots.
struct TwoSides : Rig {
    TwoSides()
    {
        put(0, 0, noteWith(60));
        put(0, 4, noteWith(64));
        put(1, 0, Stop{});
        automate({0, 0}, dull);
        automate({1, 2}, loud);
        app.workspace.showSide(PatternSide::automation);
    }

    void automate(SlotPosition position, const AutomationNote& note)
    {
        REQUIRE(app.editor.apply(setAutomationNote(app.workspace.shownPlace(), position, note)).ok());
        deliverChanges();
    }
    Automation back() const { return app.workspace.shownAutomation(); }
    SlotGrid front() const { return app.workspace.shownSlots(); }
};

} // namespace

TEST_CASE("what works on the selected slots changes only the side in view")
{
    struct Case {
        const char* what;
        void (*edit)(Workspace&);
        Automation after;
    };
    const std::vector<Case> cases{
        {"Clear", [](Workspace& w) { w.clear(); }, {}},
        {"Cut", [](Workspace& w) { w.cut(); }, {}},
        {"Rotate", [](Workspace& w) { w.rotate(1); }, {{{0, 1}, dull}, {{1, 3}, loud}}},
        {"a move", [](Workspace& w) { w.dropSelection({.tracks = 4, .steps = 1}, DragAction::move); },
         {{{4, 1}, dull}, {{5, 3}, loud}}},
        {"a copy", [](Workspace& w) { w.dropSelection({.steps = 8}, DragAction::copy); },
         {{{0, 0}, dull}, {{1, 2}, loud}, {{0, 8}, dull}, {{1, 10}, loud}}},
        {"Clone to the right", [](Workspace& w) { w.cloneToTheRight(); },
         {{{0, 0}, dull}, {{1, 2}, loud}, {{0, 8}, dull}, {{1, 10}, loud}}},
        {"Shift and an arrow", [](Workspace& w) { w.carrySelection({.tracks = 1}); w.dropCarried(); },
         {{{1, 0}, dull}, {{2, 2}, loud}}},
    };
    for (const Case& each : cases) {
        CAPTURE(each.what);
        TwoSides rig;
        const auto front = rig.front();
        const auto back = rig.back();
        rig.app.workspace.select({.track = 0, .step = 0, .tracks = 2, .steps = 8});
        each.edit(rig.app.workspace);
        CHECK(rig.back() == each.after);
        CHECK(rig.front() == front);
        rig.app.workspace.undo();
        CHECK(rig.back() == back);
        CHECK(rig.app.workspace.side() == PatternSide::automation);
    }
}

TEST_CASE("on the front, the automation notes behind it stay")
{
    TwoSides rig;
    const auto back = rig.back();
    rig.app.workspace.showSide(PatternSide::notes);
    rig.app.workspace.selectAll();
    rig.app.workspace.cut();
    CHECK_FALSE(rig.noteAt(0, 0));
    CHECK(rig.back() == back);
}

TEST_CASE("each side keeps what was copied there, and pastes only that")
{
    TwoSides rig;
    Workspace& workspace = rig.app.workspace;
    workspace.tapSlot({0, 0});
    CHECK_FALSE(workspace.canPaste());
    workspace.copy();
    CHECK(workspace.canPaste());

    workspace.showSide(PatternSide::notes);
    CHECK_FALSE(workspace.canPaste());
    workspace.tapSlot({0, 4});
    workspace.copy();
    workspace.tapSlot({2, 8});
    workspace.paste();
    CHECK(rig.noteAt(2, 8)->pitch == Pitch(64));
    CHECK(rig.back().size() == 2);

    workspace.showSide(PatternSide::automation);
    workspace.tapSlot({3, 9});
    workspace.paste();
    CHECK(rig.back().at({3, 9}) == dull);
    CHECK(rig.at(3, 9) == Slot{});
}

TEST_CASE("Backspace erases to the left on the side in view")
{
    TwoSides rig;
    const auto front = rig.front();
    rig.app.workspace.tapSlot({0, 1});
    rig.app.workspace.eraseToTheLeft();
    CHECK(rig.back() == Automation{{{1, 2}, loud}});
    CHECK(rig.front() == front);
    CHECK(rig.app.workspace.redness() > 0);
    rig.app.workspace.showSide(PatternSide::notes);
    CHECK(rig.app.workspace.redness() == 0); // Nothing was erased here.
}

TEST_CASE("on the back, keys sound but write nothing, and what belongs to notes does nothing")
{
    TwoSides rig;
    Workspace& workspace = rig.app.workspace;
    workspace.tapSlot({0, 0});
    const auto song = rig.app.editor.snapshot();

    const Press key = workspace.pressKey(Pitch(72));
    CHECK(rig.run(4000) > 0.01f);
    workspace.letGo(key);
    workspace.enterNote(Pitch(72));
    workspace.enterStop();
    workspace.transpose(12);
    workspace.setInstrumentOfNotes();
    workspace.setVelocity(Velocity(10));
    CHECK(rig.app.editor.snapshot() == song);
    CHECK_FALSE(workspace.isNoteSelected());

    workspace.showSide(PatternSide::notes);
    CHECK(workspace.velocity() == Velocity(127)); // The slider shows the note at the cursor again.
}

TEST_CASE("on the back, a tap and a step let nothing be heard")
{
    TwoSides rig;
    rig.app.toggles.set(Toggle::hearTappedNote, true);
    rig.app.toggles.set(Toggle::hearStep, true);
    rig.app.workspace.hearSlot({0, 0});
    rig.app.workspace.tapSlot({0, 3});
    rig.app.workspace.letGo(rig.app.workspace.pressStep(1));
    rig.app.workspace.stepBack();
    rig.app.workspace.stepForward();
    CHECK(rig.run(8000) == 0);

    rig.app.workspace.showSide(PatternSide::notes);
    rig.app.workspace.hearSlot({0, 0});
    CHECK(rig.run(8000) > 0.01f);
}

TEST_CASE("Glide is for the automation note at the cursor on the back, and for the note on the front")
{
    TwoSides rig;
    Workspace& workspace = rig.app.workspace;
    workspace.tapSlot({0, 0});
    CHECK(workspace.glideAtCursor() == false);
    workspace.setGlideAtCursor(true);
    CHECK(rig.back().at({0, 0}).glide);
    CHECK_FALSE(rig.noteAt(0, 0)->glide);
    workspace.tapSlot({0, 4}); // Only the front has something here.
    CHECK_FALSE(workspace.glideAtCursor().has_value());

    workspace.showSide(PatternSide::notes);
    CHECK(workspace.glideAtCursor() == false);
    workspace.setGlideAtCursor(true);
    CHECK(rig.noteAt(0, 4)->glide);
}

TEST_CASE("a new automation note changes nothing yet, and one that is there stays as it is")
{
    TwoSides rig;
    Workspace& workspace = rig.app.workspace;
    workspace.putAutomationNote({7, 9});
    CHECK(rig.back().at({7, 9}) == AutomationNote{});
    CHECK(workspace.cursor() == SlotPosition{7, 9});
    workspace.putAutomationNote({0, 0});
    CHECK(rig.back().at({0, 0}) == dull);
    CHECK(workspace.cursor() == SlotPosition{0, 0});

    workspace.showSide(PatternSide::notes);
    workspace.putAutomationNote({7, 10});
    CHECK_FALSE(rig.back().contains({7, 10}));
}

TEST_CASE("Undo and Redo show the side that they change")
{
    TwoSides rig;
    Workspace& workspace = rig.app.workspace;
    workspace.putAutomationNote({7, 9});
    workspace.showSide(PatternSide::notes);
    workspace.tapSlot({6, 1});
    workspace.enterNote(Pitch(50));
    workspace.showSide(PatternSide::automation);

    workspace.undo();
    CHECK(workspace.side() == PatternSide::notes);
    CHECK_FALSE(rig.noteAt(6, 1));
    workspace.undo();
    CHECK(workspace.side() == PatternSide::automation);
    CHECK_FALSE(rig.back().contains({7, 9}));
    workspace.redo();
    CHECK(workspace.side() == PatternSide::automation);
    workspace.redo();
    CHECK(workspace.side() == PatternSide::notes);

    // The tempo is on neither side.
    workspace.change(setTempo(Tempo(90)));
    workspace.showSide(PatternSide::automation);
    workspace.undo();
    CHECK(workspace.side() == PatternSide::automation);
}

TEST_CASE("Undo and Redo of the first note in an empty slot of the song show its side too")
{
    TwoSides rig;
    Workspace& workspace = rig.app.workspace;
    rig.openTwoColumns(); // The second one has only its first row.
    workspace.selectInOrder(1, std::nullopt);
    REQUIRE_FALSE(rig.app.editor.song().order[1].at(1));

    workspace.showSide(PatternSide::automation);
    workspace.putAutomationNote({5, 3});
    REQUIRE(rig.app.editor.song().order[1].at(1));
    workspace.showSide(PatternSide::notes);
    workspace.undo();
    CHECK(workspace.side() == PatternSide::automation);
    workspace.showSide(PatternSide::notes);
    workspace.redo();
    CHECK(workspace.side() == PatternSide::automation);
    workspace.undo();

    workspace.showSide(PatternSide::notes);
    workspace.tapSlot({5, 3});
    workspace.enterNote(Pitch{60});
    workspace.showSide(PatternSide::automation);
    workspace.undo();
    CHECK(workspace.side() == PatternSide::notes);
    workspace.showSide(PatternSide::automation);
    workspace.redo();
    CHECK(workspace.side() == PatternSide::notes);
}

TEST_CASE("Undo and Redo of a whole pattern keep the side that is in view")
{
    TwoSides rig;
    Workspace& workspace = rig.app.workspace;
    rig.openTwoColumns();
    rig.put(0, 0, noteWith(60)); // Only on the front of the first pattern.
    const auto check = [&](const char* what, const Command& command) {
        CAPTURE(what);
        workspace.showSide(PatternSide::automation);
        REQUIRE(workspace.change(command));
        workspace.undo();
        CHECK(workspace.side() == PatternSide::automation);
        workspace.redo();
        CHECK(workspace.side() == PatternSide::automation);
        workspace.undo();
    };
    check("a copy in an empty slot", copyPatternTo({0, 0}, {1, 1}, CopyOfPattern::withNewNumber));
    check("a copy in place of another", copyPatternTo({0, 0}, {1, 0}, CopyOfPattern::withNewNumber));
    check("a move to an empty slot", movePattern({0, 0}, {1, 1}));
    check("a pattern taken out", removeFromColumn({0, 0}));
    check("a copy of the column", copyColumn(0));
}

TEST_CASE("Follow stays on across both sides and note recording resumes on return")
{
    TwoSides rig;
    Workspace& workspace = rig.app.workspace;
    workspace.showSide(PatternSide::notes);
    workspace.setRecordOn(true);
    workspace.togglePlay();
    REQUIRE(workspace.isRecording());

    workspace.showSide(PatternSide::automation);
    CHECK_FALSE(workspace.isRecording());
    CHECK(workspace.isRecordOn());
    workspace.showSide(PatternSide::notes);
    CHECK(workspace.isRecordOn());
    CHECK(workspace.isRecording());

    workspace.setWriting(false);
    workspace.showSide(PatternSide::automation);
    CHECK(workspace.isRecordOn());
    CHECK_FALSE(workspace.isArmed());
    workspace.showSide(PatternSide::notes);
    CHECK(workspace.isRecordOn());
    CHECK_FALSE(workspace.isRecording());
}

TEST_CASE("a key that is pressed on the back is not written when Undo turns the pattern over")
{
    TwoSides rig;
    Workspace& workspace = rig.app.workspace;
    workspace.showSide(PatternSide::notes);
    workspace.tapSlot({8, 0});
    workspace.enterNote(Pitch{50});
    workspace.showSide(PatternSide::automation);
    workspace.tapSlot({8, 0});

    const Press first = workspace.pressKey(Pitch{60});
    rig.clock += std::chrono::milliseconds{70};
    const Press second = workspace.pressKey(Pitch{64}); // It waits, because it can belong to the first one.
    workspace.undo();
    REQUIRE(workspace.side() == PatternSide::notes);
    const auto notes = rig.front();
    rig.clock += std::chrono::milliseconds{500};
    Rig::waitForTimers();
    workspace.letGo(first);
    workspace.letGo(second);
    CHECK(rig.front() == notes);
    CHECK(rig.app.editor.canRedo());
}

TEST_CASE("the pattern is turned over neither during a drag nor while Clone waits, and that ends a chord")
{
    TwoSides rig;
    Workspace& workspace = rig.app.workspace;
    workspace.setDragging(true);
    workspace.showSide(PatternSide::notes);
    CHECK(workspace.side() == PatternSide::automation);
    workspace.setDragging(false);
    workspace.tapSlot({0, 0});
    workspace.pressClone();
    workspace.showSide(PatternSide::notes);
    CHECK(workspace.side() == PatternSide::automation);
    workspace.cancelHalfDone();

    workspace.showSide(PatternSide::notes);
    workspace.tapSlot({8, 0});
    const Press key = workspace.pressKey(Pitch(60));
    workspace.showSide(PatternSide::automation);
    CHECK_FALSE(workspace.hasOpenChord());
    CHECK(rig.noteAt(8, 0));
    workspace.letGo(key);
    CHECK(rig.back().size() == 2);
}

TEST_CASE("another song begins with its notes")
{
    TwoSides rig;
    REQUIRE(rig.app.workspace.openSong(makeNewSong()).ok());
    CHECK(rig.app.workspace.side() == PatternSide::notes);
}

TEST_CASE("disjoint automation edits keep the front and the unselected automation intact")
{
    TwoSides rig;
    auto& w = rig.app.workspace;
    rig.automate({0, 1}, loud);
    const auto front = rig.front();
    const auto before = rig.back();
    CellSelection cells;
    cells.click({2, 1}, false, true);
    w.selectCells(cells);
    w.setGlideAtCursor(true);
    CHECK(rig.back().at({0, 0}).glide);
    w.undo();
    w.cut();
    CHECK(rig.back() == Automation{{{0, 1}, loud}});
    w.undo();
    CHECK(rig.back() == before);
    w.dropSelection({.steps = 1}, DragAction::move);
    CHECK(rig.back() == Automation{{{0, 1}, dull}, {{1, 3}, loud}});
    CHECK(rig.front() == front);
}
