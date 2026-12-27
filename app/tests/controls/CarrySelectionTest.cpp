#include "WritingRig.h"

#include "core/edit/SongCommands.h"

#include <chrono>
#include <functional>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr SlotDistance left{.steps = -1}, right{.steps = 1}, up{.tracks = -1}, down{.tracks = 1};

Note noteOf(int pitch)
{
    return {.pitch = Pitch(pitch)};
}

/// C and E on steps 5 and 6 of track 2 are selected. A stop is on step 7, and D on step 8.
struct CarryRig : WritingRig {
    CarryRig() : WritingRig(false)
    {
        put(1, 4, noteOf(60));
        put(1, 5, noteOf(64));
        put(1, 6, Stop{});
        put(1, 7, noteOf(62));
        workspace.select(block);
        start = app.editor.song();
        startStep = app.editor.undoStepNumber();
    }

    void carry(const std::vector<SlotDistance>& arrows)
    {
        for (const auto& arrow : arrows)
            workspace.carrySelection(arrow);
    }
    /// The song at the start with these two notes moved, as a drag with the mouse does it.
    Song dragged(SlotDistance distance) const
    {
        Song song = start;
        REQUIRE(moveSlots(0, block, distance).change(song).ok());
        return song;
    }
    bool hasNewStep() const { return app.editor.undoStepNumber() != startStep; }

    static constexpr SlotRect block{.track = 1, .step = 4, .tracks = 1, .steps = 2};
    Workspace& workspace = app.workspace;
    Song start;
    std::optional<std::size_t> startStep;
};

} // namespace

TEST_CASE("Shift with the arrow keys moves what is selected like a drag, and what it only passes over comes back")
{
    CarryRig rig;
    SlotDistance soFar;
    for (const auto& arrow : {right, right, right, right, down, left, up, up, left}) {
        rig.carry({arrow});
        soFar = {soFar.tracks + arrow.tracks, soFar.steps + arrow.steps};
        CAPTURE(soFar.tracks);
        CAPTURE(soFar.steps);
        CHECK(rig.app.editor.song() == rig.dragged(soFar)); // At once, so a playing song is heard with it.
        CHECK(rig.workspace.selection() ==
              SlotRect{.track = 1 + soFar.tracks, .step = 4 + soFar.steps, .tracks = 1, .steps = 2});
        CHECK(rig.workspace.cursor() == SlotPosition{1 + soFar.tracks, 4 + soFar.steps});
        CHECK(rig.workspace.carriedFrom() == rig.block);
    }
    rig.workspace.dropCarried();
    CHECK(rig.app.editor.song() == rig.dragged(soFar));
    CHECK_FALSE(rig.workspace.isCarrying());
    CHECK_FALSE(rig.workspace.carriedFrom().has_value());
}

TEST_CASE("the whole way is one step to undo, and Undo and Redo also select what they move")
{
    CarryRig rig;
    rig.carry({right, right, down});
    rig.workspace.dropCarried();
    const auto there = rig.workspace.selection();
    for (int round = 0; round < 2; ++round) {
        rig.workspace.undo();
        CHECK(rig.app.editor.song() == rig.start);
        CHECK(rig.app.editor.undoStepNumber() == rig.startStep);
        CHECK(rig.workspace.selection() == rig.block);
        rig.workspace.redo();
        CHECK(rig.app.editor.song() == rig.dragged({.tracks = 1, .steps = 2}));
        CHECK(rig.workspace.selection() == there);
    }
}

TEST_CASE("Shift goes up in between: the next arrow begins another move, and what lies there is replaced")
{
    CarryRig rig;
    rig.carry({right, right}); // Onto the stop and D.
    rig.workspace.dropCarried();
    rig.carry({right});
    rig.workspace.dropCarried();
    CHECK(rig.slotsOn(7) == "- - - -");
    CHECK(rig.noteAt(1, 7)->pitch == Pitch(60));
    CHECK(rig.noteAt(1, 8)->pitch == Pitch(64));
    rig.workspace.undo();
    CHECK(rig.app.editor.song() == rig.dragged({.steps = 2}));
    rig.workspace.undo();
    CHECK(rig.app.editor.song() == rig.start);
}

TEST_CASE("carried notes stop at the edges of the grid, and come back from there with the first arrow")
{
    CarryRig rig;
    rig.carry(std::vector(40, left));
    CHECK(rig.app.editor.song() == rig.dragged({.steps = -4}));
    rig.carry(std::vector(40, up));
    CHECK(rig.app.editor.song() == rig.dragged({.tracks = -1, .steps = -4}));
    rig.carry({right, down});
    CHECK(rig.app.editor.song() == rig.dragged({.steps = -3}));
    rig.carry(std::vector(40, right));
    CHECK(rig.app.editor.song() == rig.dragged({.steps = 26}));
    rig.carry(std::vector(40, down));
    CHECK(rig.workspace.selection() == SlotRect{.track = 15, .step = 30, .tracks = 1, .steps = 2});
}

TEST_CASE("back where it began, and Escape, leave no step to undo and keep what could be redone")
{
    for (const bool isEscape : {true, false}) {
        CAPTURE(isEscape);
        CarryRig rig;
        rig.workspace.change(setTempo(Tempo{90}));
        rig.workspace.undo();
        rig.carry({right, down});
        CHECK(rig.hasNewStep());
        if (isEscape) {
            rig.workspace.putCarriedBack();
        } else {
            rig.carry({up, left});
            rig.workspace.dropCarried();
        }
        CHECK_FALSE(rig.workspace.isCarrying());
        CHECK(rig.app.editor.song() == rig.start);
        CHECK(rig.workspace.selection() == rig.block);
        CHECK_FALSE(rig.hasNewStep());
        CHECK(rig.app.editor.canRedo());
    }
}

TEST_CASE("it moves also when a drag would copy, and does nothing with empty slots, a held grid, Clone or Select")
{
    CarryRig rig;
    rig.workspace.setDragAction(DragAction::copy);
    rig.carry({right});
    CHECK(rig.app.editor.song() == rig.dragged({.steps = 1}));
    rig.workspace.putCarriedBack();

    const std::vector<std::pair<const char*, std::function<void()>>> events{
        {"empty slots", [&] { rig.workspace.select(SlotRect::spanning({5, 5}, {6, 6})); }},
        {"a held grid", [&] { rig.workspace.setDragging(true); }},
        {"Clone", [&] { rig.workspace.setDragging(false), rig.workspace.select(rig.block), rig.workspace.pressClone(); }},
        {"Select", [&] { rig.workspace.pressSelect(); }}};
    for (const auto& [name, happens] : events) {
        CAPTURE(name);
        happens();
        const auto selected = rig.workspace.selection();
        rig.carry({right, down});
        CHECK_FALSE(rig.workspace.isCarrying());
        CHECK(rig.app.editor.song() == rig.start);
        CHECK(rig.workspace.selection() == selected);
    }
}

TEST_CASE("while Shift is held, keys only sound, and write again after it")
{
    CarryRig rig;
    rig.carry({down});
    const auto carried = rig.app.editor.song();
    rig.touch(1, 48);
    CHECK(rig.app.editor.song() == carried);
    CHECK(rig.workspace.hasHeldNoteOwners());
    rig.lift(1);
    rig.workspace.dropCarried();
    rig.touch(1, 48);
    CHECK(rig.app.editor.song() != carried);
}

TEST_CASE("a key that still waits when the move ends is only heard, however the move ends")
{
    const std::vector<std::pair<const char*, std::function<void(CarryRig&)>>> events{
        {"Shift goes up", [](auto& rig) { rig.workspace.dropCarried(); }},
        {"Escape", [](auto& rig) { rig.workspace.putCarriedBack(); }},
        {"Undo", [](auto& rig) { rig.workspace.undo(); }},
        {"the tempo, and then Shift goes up",
         [](auto& rig) { rig.workspace.change(setTempo(Tempo{90})), rig.workspace.dropCarried(); }}};
    for (const auto& [name, happens] : events) {
        CAPTURE(name);
        CarryRig rig;
        rig.carry({down});
        rig.touch(1, 48);
        rig.clock += std::chrono::milliseconds{200};
        rig.touch(2, 52);
        REQUIRE(rig.workspace.hasWaitingKeys());
        happens(rig);
        const auto song = rig.app.editor.song();
        const auto step = rig.app.editor.undoStepNumber();
        CHECK_FALSE(rig.workspace.hasWaitingKeys());
        CHECK(rig.workspace.hasHeldNoteOwners());
        rig.clock += std::chrono::milliseconds{300};
        rig.lift(2);
        rig.lift(1);
        CHECK(rig.app.editor.song() == song);
        CHECK(rig.app.editor.undoStepNumber() == step);
        CHECK_FALSE(rig.workspace.hasHeldNoteOwners());
        CHECK_FALSE(rig.keys().hasHeldKeys());
    }
}

TEST_CASE("another change ends the move, and the next arrow begins a new one from there")
{
    const std::vector<std::pair<const char*, std::function<void(CarryRig&)>>> events{
        {"the tempo", [](auto& rig) { rig.workspace.change(setTempo(Tempo{90})); }},
        {"the same tempo again", [](auto& rig) { rig.workspace.change(setTempo(rig.app.editor.song().tempo)); }},
        {"a pitch button", [](auto& rig) { rig.workspace.transpose(12); }}};
    for (const auto& [name, happens] : events) {
        CAPTURE(name);
        CarryRig rig;
        rig.carry({down});
        happens(rig);
        const auto changed = rig.app.editor.song();
        rig.carry({down, right, left});
        rig.workspace.dropCarried();
        CHECK(rig.workspace.selection().track == 3);
        rig.workspace.undo();
        CHECK(rig.app.editor.song() == changed); // One step for all three arrows.
        if (changed != rig.dragged(down))
            rig.workspace.undo();
        CHECK(rig.app.editor.song() == rig.dragged(down));
        rig.workspace.undo();
        CHECK(rig.app.editor.song() == rig.start);
    }
}

TEST_CASE("Undo while Shift is held takes back the whole move")
{
    CarryRig rig;
    rig.carry({down, down});
    rig.workspace.undo();
    CHECK(rig.app.editor.song() == rig.start);
    CHECK(rig.workspace.selection() == rig.block);
    CHECK_FALSE(rig.workspace.isCarrying());
}

TEST_CASE("notes that pass over a row without a pattern leave none behind")
{
    CarryRig rig;
    Song song = rig.start;
    song.order.at(0).at(1).reset();
    REQUIRE(rig.workspace.openSong(song).ok());
    rig.workspace.select(rig.block);
    rig.carry(std::vector(5, down)); // Track 7 is in the second row.
    CHECK(rig.app.editor.song().order.at(0).at(1).has_value());
    CHECK(rig.noteAt(6, 4) != nullptr);
    rig.carry(std::vector(4, up));
    CHECK_FALSE(rig.app.editor.song().order.at(0).at(1).has_value());
}
