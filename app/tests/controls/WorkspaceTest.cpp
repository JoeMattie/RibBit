#include "SinglePatterns.h"
#include "core/edit/InstrumentCommands.h"
#include "files/NewProject.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
constexpr int lastStep = stepCount - 1, lastTrack = trackCount - 1;
}

TEST_CASE("a note goes in at the cursor, which stays put")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    workspace.tapSlot({2, 5});
    workspace.setVelocity(Velocity(90));
    workspace.enterNote(Pitch(64));
    REQUIRE(rig.noteAt(2, 5));
    CHECK(*rig.noteAt(2, 5) == noteWith(64, 90));
    CHECK(workspace.cursor() == SlotPosition{2, 5});
}

TEST_CASE("a new note replaces all that was in the slot")
{
    Rig rig;
    rig.put(0, 0, Note{.pitch = Pitch(50), .velocity = Velocity(20), .glide = true});
    rig.app.workspace.enterNote(Pitch(60));
    CHECK(*rig.noteAt(0, 0) == noteWith(60, 20)); // Velocity has shown that of the note under the cursor.
}

TEST_CASE("with the toggle on, the cursor moves on after a note and wraps on the same track")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.app.toggles.set(Toggle::moveCursorAfterNote, true);
    workspace.tapSlot({3, lastStep - 1});
    workspace.enterNote(Pitch(60));
    CHECK(workspace.cursor() == SlotPosition{3, lastStep});
    workspace.enterNote(Pitch(62));
    CHECK(workspace.cursor() == SlotPosition{3, 0});
    CHECK(workspace.selection() == SlotRect::single({3, 0}));
}

TEST_CASE("on one track, a stop fills only the cursor's slot, and moves the cursor only with the toggle on")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    workspace.select(SlotRect::spanning({1, 4}, {1, 8}));
    workspace.enterStop();
    CHECK(std::holds_alternative<Stop>(rig.at(1, 4)));
    CHECK(std::holds_alternative<Empty>(rig.at(1, 5)));
    CHECK(workspace.cursor() == SlotPosition{1, 4});

    rig.app.toggles.set(Toggle::moveCursorAfterNote, true);
    workspace.enterStop();
    CHECK(workspace.cursor() == SlotPosition{1, 5});
}

TEST_CASE("Stop note puts one stop on each selected track, on the cursor's step, and one Undo takes them out")
{
    // All that a slot can hold, with gaps between, in and beside the selection.
    const Slot glide = Note{.pitch = Pitch(50), .velocity = Velocity(20), .glide = true};
    const std::vector<Slot> kinds{Note{}, Empty{}, glide, Stop{}, PatternBreak{}, Empty{}, Note{}};
    Song before = songWithFourPatterns();
    for (int track = 0; track < trackCount; ++track)
        for (int step = 0; step < stepCount; ++step)
            slotIn(before, 0, {track, step}) = kinds.at(static_cast<std::size_t>(track * 3 + step) % kinds.size());

    const auto check = [&](const SlotRect& selected, bool toggleOn) {
        CAPTURE(toggleOn);
        CAPTURE(selected.track);
        CAPTURE(selected.tracks);
        CAPTURE(selected.step);
        CAPTURE(selected.steps);
        Rig rig;
        Workspace& workspace = rig.app.workspace;
        rig.app.toggles.set(Toggle::moveCursorAfterNote, toggleOn);
        REQUIRE(workspace.openSong(before).ok());
        workspace.select(selected);
        workspace.enterStop();

        Song expected = before;
        for (int track = selected.track; track < selected.track + selected.tracks; ++track)
            slotIn(expected, 0, {track, selected.step}) = Stop{};
        CHECK(rig.app.editor.song() == expected);
        const SlotPosition next{selected.track, (selected.step + 1) % stepCount};
        CHECK(workspace.cursor() == (toggleOn ? next : SlotPosition{selected.track, selected.step}));
        const SlotRect onNextStep{.track = selected.track, .step = next.step, .tracks = selected.tracks, .steps = 1};
        CHECK(workspace.selection() == (toggleOn ? onNextStep : selected));

        workspace.undo();
        CHECK(rig.app.editor.song() == before);
        CHECK_FALSE(rig.app.editor.canUndo());
    };
    for (const bool toggleOn : {false, true})
        for (const int tracks : {1, 3, trackCount})
            for (const int track : {0, (trackCount - tracks) / 2, trackCount - tracks})
                for (const int steps : {1, 5})
                    for (const int step : {0, 9, stepCount - steps})
                        check({.track = track, .step = step, .tracks = tracks, .steps = steps}, toggleOn);
}

TEST_CASE("Stop note where all selected tracks have a stop already leaves nothing to undo")
{
    Rig rig;
    Song song = songWithFourPatterns();
    for (const int track : {3, 4, 5})
        slotIn(song, 0, {track, 7}) = Stop{};
    REQUIRE(rig.app.workspace.openSong(song).ok());
    rig.app.workspace.select(SlotRect::spanning({3, 7}, {5, 7}));
    rig.app.workspace.enterStop();
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("after Track and All, Stop note works on the step where the cursor is")
{
    for (const bool allTracks : {false, true}) {
        CAPTURE(allTracks);
        Rig rig;
        Workspace& workspace = rig.app.workspace;
        workspace.tapSlot({5, 12});
        allTracks ? workspace.selectAll() : workspace.selectTrack();
        workspace.enterStop();
        for (int track = 0; track < trackCount; ++track)
            for (int step = 0; step < stepCount; ++step)
                CHECK(std::holds_alternative<Stop>(rig.at(track, step)) == (step == 12 && (allTracks || track == 5)));
    }
}

TEST_CASE("Stop note on rows without a pattern makes one for each, and one Undo takes them out again")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    openTwoPatterns(rig); // Only the first row has patterns.
    const Song before = rig.app.editor.song();
    workspace.tapSlot({0, 3});
    workspace.selectAll();
    workspace.enterStop();
    for (int row = 0; row < rowCount; ++row)
        CHECK(workspace.shownColumn().at(row).has_value());
    for (int track = 0; track < trackCount; ++track)
        CHECK(std::holds_alternative<Stop>(rig.at(track, 3)));
    workspace.undo();
    CHECK(rig.app.editor.song() == before);
}

TEST_CASE("when the song has no room for another pattern, Stop note writes nothing on any track and says so")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.app.toggles.set(Toggle::moveCursorAfterNote, true);
    Song song = songWithFourPatterns();
    song.order.at(0).at(3).reset();
    song.patterns.clear();
    for (int number = 0; number < mostPatterns; ++number) {
        Pattern pattern;
        pattern.id = patternWithNumber(number);
        pattern.at({0, 0}) = Note{};
        song.patterns.push_back(pattern);
    }
    REQUIRE(workspace.openSong(song).ok());
    rig.deliverChanges();
    const Ear ear(workspace);
    workspace.tapSlot({10, 3});
    workspace.selectAll();
    workspace.enterStop();
    CHECK(ear.message.contains("patterns at most"));
    CHECK_FALSE(rig.app.editor.canUndo());
    CHECK(workspace.cursor() == SlotPosition{10, 3});
    CHECK(workspace.selection() == SlotRect::wholeGrid());

    workspace.select(SlotRect::spanning({8, 3}, {11, 3})); // This row has a pattern.
    workspace.enterStop();
    for (int track = 8; track < 12; ++track)
        CHECK(std::holds_alternative<Stop>(rig.at(track, 3)));
}

TEST_CASE("a pattern break never moves the cursor")
{
    for (const bool toggleOn : {false, true}) {
        Rig rig;
        rig.app.toggles.set(Toggle::moveCursorAfterNote, toggleOn);
        rig.app.workspace.tapSlot({0, 8});
        rig.app.workspace.enterBreak();
        CHECK(std::holds_alternative<PatternBreak>(rig.at(0, 8)));
        CHECK(rig.app.workspace.cursor() == SlotPosition{0, 8});
    }
}

TEST_CASE("the step buttons wrap at both ends of the track")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    workspace.tapSlot({4, 0});
    workspace.stepBack();
    CHECK(workspace.cursor() == SlotPosition{4, lastStep});
    workspace.stepForward();
    CHECK(workspace.cursor() == SlotPosition{4, 0});
}

TEST_CASE("selecting keeps the cursor inside the selection")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    workspace.select(SlotRect::spanning({5, 9}, {2, 3})); // Dragged up and to the left.
    CHECK(workspace.cursor() == SlotPosition{2, 3});
    workspace.selectTrack();
    CHECK(workspace.selection() == SlotRect::wholeTrack(2));
    CHECK(workspace.cursor() == SlotPosition{2, 3});
    workspace.selectAll();
    CHECK(workspace.selection() == SlotRect::wholeGrid());
    workspace.tapSlot({1, 1});
    CHECK(workspace.selection() == SlotRect::single({1, 1}));
}

TEST_CASE("tapping a note moves the slider to its loudness, and the next note gets it")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.put(0, 3, noteWith(60, 40));
    rig.put(0, 4, Stop{});
    workspace.tapSlot({0, 3});
    CHECK(workspace.velocity() == Velocity(40));
    for (const int step : {4, 5}) { // A stop and an empty slot leave it alone.
        workspace.tapSlot({0, step});
        CHECK(workspace.velocity() == Velocity(40));
    }
    workspace.enterNote(Pitch(61));
    CHECK(rig.noteAt(0, 5)->velocity == Velocity(40));
}

TEST_CASE("the slider changes the cursor's note, or every selected note with the toggle on")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.put(0, 0, noteWith(60));
    rig.put(0, 1, noteWith(62));
    workspace.select(SlotRect::spanning({0, 0}, {0, 3}));

    workspace.setVelocity(Velocity(70));
    CHECK(rig.noteAt(0, 0)->velocity == Velocity(70));
    CHECK(rig.noteAt(0, 1)->velocity == Velocity(127));

    rig.app.toggles.set(Toggle::velocityChangesSelection, true);
    workspace.setVelocity(Velocity(30));
    CHECK(rig.noteAt(0, 0)->velocity == Velocity(30));
    CHECK(rig.noteAt(0, 1)->velocity == Velocity(30));
    CHECK(std::holds_alternative<Empty>(rig.at(0, 2)));
}

TEST_CASE("moving the slider with no note at the cursor changes nothing in the song")
{
    Rig rig;
    rig.app.workspace.setVelocity(Velocity(10));
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("copy, cut and clear work on the whole selection")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.put(0, 0, noteWith(60));
    rig.put(1, 1, Stop{});
    CHECK_FALSE(workspace.canPaste());
    workspace.select(SlotRect::spanning({0, 0}, {1, 1}));
    workspace.copy();
    CHECK(workspace.canPaste());
    CHECK(rig.noteAt(0, 0));
    workspace.cut();
    CHECK(workspace.shownSlots() == SlotGrid{});
    workspace.undo();
    CHECK(rig.noteAt(0, 0));
    workspace.clear();
    CHECK(workspace.shownSlots() == SlotGrid{});
    CHECK(workspace.selection() == SlotRect::spanning({0, 0}, {1, 1}));
}

TEST_CASE("paste goes in at the cursor, which moves on by the width of the block and wraps")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.put(0, 0, noteWith(60));
    rig.put(0, 2, noteWith(64));
    workspace.select(SlotRect::spanning({0, 0}, {0, 2}));
    workspace.copy();
    if (!rig.coreCan(pasteSlots(workspace.shownPlace(), {0, 0}, {.tracks = 1, .steps = 1, .slots = {Empty{}}})))
        return;

    workspace.tapSlot({0, 8});
    workspace.paste();
    CHECK(rig.noteAt(0, 10)->pitch == Pitch(64));
    CHECK(workspace.cursor() == SlotPosition{0, 11});

    workspace.tapSlot({0, 30});
    workspace.paste();
    CHECK(rig.noteAt(0, 30));
    CHECK(rig.noteAt(0, 0)->pitch == Pitch(60)); // What does not fit is left out. It does not come round.
    CHECK(workspace.cursor() == SlotPosition{0, 1});
}

TEST_CASE("gaps in a pasted block erase, unless the toggle is off")
{
    for (const bool erase : {true, false}) {
        Rig rig;
        Workspace& workspace = rig.app.workspace;
        rig.app.toggles.set(Toggle::pastedGapsErase, erase);
        rig.put(0, 0, noteWith(60));
        rig.put(5, 1, noteWith(72));
        workspace.select(SlotRect::spanning({0, 0}, {0, 1}));
        workspace.copy();
        workspace.tapSlot({5, 0});
        if (!rig.coreCan(pasteSlots(workspace.shownPlace(), {0, 0}, {.tracks = 1, .steps = 1, .slots = {Empty{}}})))
            return;
        workspace.paste();
        CHECK(rig.noteAt(5, 0));
        CHECK((rig.noteAt(5, 1) == nullptr) == erase);
    }
}

TEST_CASE("dragging moves until it is set to copy, and then stays that way")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    Ear ear(workspace);
    CHECK(workspace.dragAction() == DragAction::move);
    workspace.setDragAction(DragAction::copy);
    CHECK(ear.modeChanges == 1);
    workspace.tapSlot({3, 3});
    REQUIRE(workspace.openSong(makeNewSong()).ok());
    CHECK(workspace.dragAction() == DragAction::copy);
}

TEST_CASE("letting go where the drag began changes nothing")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.put(0, 0, noteWith(60));
    const Song before = rig.app.editor.song();
    for (const DragAction action : {DragAction::move, DragAction::copy}) {
        workspace.dropSelection({}, action);
        workspace.dropSelection({.tracks = -1, .steps = -1}, action); // The grid ends there.
    }
    CHECK(rig.app.editor.song() == before);
    workspace.undo();
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("a moved block stops at the edge, and the cursor and selection go with it")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.put(6, 28, noteWith(60));
    const SlotRect block = SlotRect::spanning({6, 28}, {6, 29});
    workspace.select(block);
    if (!rig.coreCan(moveSlots(workspace.shownPlace(), block, {.tracks = 1, .steps = 1})))
        return;
    workspace.dropSelection({.tracks = trackCount, .steps = 9}, DragAction::move);
    CHECK(rig.noteAt(lastTrack, 30));
    CHECK_FALSE(rig.noteAt(6, 28));
    CHECK(workspace.selection() == SlotRect::spanning({lastTrack, 30}, {lastTrack, 31}));
    CHECK(workspace.cursor() == SlotPosition{lastTrack, 30});
}

TEST_CASE("a copied block leaves the first one where it was, and the selection goes with the copy")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.put(0, 0, noteWith(60));
    rig.put(2, 9, noteWith(72));
    const SlotRect block = SlotRect::spanning({0, 0}, {0, 1});
    workspace.select(block);
    if (!rig.coreCan(pasteSlots(workspace.shownPlace(), {0, 0}, {.tracks = 1, .steps = 1, .slots = {Empty{}}})))
        return;
    workspace.dropSelection({.tracks = 2, .steps = 8}, DragAction::copy);
    CHECK(rig.noteAt(0, 0));
    CHECK(rig.noteAt(2, 8)->pitch == Pitch(60));
    CHECK(rig.noteAt(2, 9)->pitch == Pitch(72)); // A gap in the block erases nothing.
    CHECK(workspace.selection() == SlotRect::spanning({2, 8}, {2, 9}));
    CHECK_FALSE(workspace.canPaste()); // The clipboard is left alone.
    workspace.undo();
    CHECK_FALSE(rig.noteAt(2, 8));
}

TEST_CASE("after a drop the cursor is at the top left of the selection")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    rig.put(2, 5, noteWith(60));
    if (!rig.coreCan(moveSlots(workspace.shownPlace(), SlotRect::single({2, 5}), {.tracks = 1})))
        return;
    workspace.tapSlot({2, 5});
    workspace.selectTrack(); // The cursor stays on step 6.
    workspace.dropSelection({.tracks = 1}, DragAction::move);
    CHECK(rig.noteAt(3, 5));
    CHECK(workspace.selection() == SlotRect::wholeTrack(3));
    CHECK(workspace.cursor() == SlotPosition{3, 0});
}

TEST_CASE("a transpose that does not fit changes nothing and says why")
{
    Rig rig;
    Ear ear(rig.app.workspace);
    rig.put(0, 0, noteWith(Pitch::highest));
    if (!rig.coreCan(transposeSlots(rig.app.workspace.shownPlace(), SlotRect::single({0, 0}), -1)))
        return;
    rig.app.workspace.transpose(1);
    CHECK(rig.noteAt(0, 0)->pitch == Pitch(Pitch::highest));
    CHECK(ear.message.isNotEmpty());
    rig.app.workspace.transpose(-12);
    CHECK(rig.noteAt(0, 0)->pitch == Pitch(Pitch::highest - 12));
}

TEST_CASE("undo and redo show the place that changed")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    openTwoPatterns(rig);
    workspace.enterNote(Pitch(60)); // In the first pattern.
    workspace.showPlace(1);
    CHECK(workspace.shownPlace() == 1);
    workspace.undo();
    CHECK(workspace.shownPlace() == 0);
    CHECK_FALSE(rig.noteAt(0, 0));
    workspace.showPlace(1);
    workspace.redo();
    CHECK(workspace.shownPlace() == 0);
    CHECK(rig.noteAt(0, 0));
}

TEST_CASE("when the place on screen is removed, the one that takes its place is shown at once")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    Ear ear(workspace);
    openTwoPatterns(rig);
    workspace.showPlace(1);
    const Command removeSecond{"Remove", std::nullopt, [](Song& song) -> Status {
                                   song.order.pop_back();
                                   return Done{};
                               }};
    REQUIRE(rig.app.editor.apply(removeSecond).ok());
    CHECK(workspace.shownPlace() == 0); // Before any message arrives.
    ear.patternChanges = 0;
    rig.deliverChanges();
    CHECK(ear.patternChanges == 1);
}

TEST_CASE("the app starts with a new song and its only pattern selected, and an opened song with the whole column")
{
    Rig rig(std::make_unique<juce::PropertySet>(), SongFiles::none());
    Workspace& workspace = rig.app.workspace;
    CHECK(rig.app.editor.song() == makeNewProject());
    CHECK(workspace.selectedSlot() == OrderSlot{0, 0});
    CHECK(workspace.cursor() == SlotPosition{});
    REQUIRE(workspace.openSong(songWithFourPatterns()).ok());
    CHECK(workspace.shownPlace() == 0);
    CHECK_FALSE(workspace.selectedSlot());
    workspace.goToSlot({0, 2});
    REQUIRE(workspace.openSong(songWithFourPatterns()).ok());
    CHECK_FALSE(workspace.selectedSlot());
    workspace.goToSlot({0, 2});
    REQUIRE(workspace.openSong(makeNewSong(), 0).ok());
    CHECK(workspace.selectedSlot() == OrderSlot{0, 0});
    CHECK(workspace.cursor() == SlotPosition{});
}

TEST_CASE("a tap on a pattern changes the column but keys still write at the note cursor")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    openTwoPatterns(rig);
    workspace.tapSlot({1, 7});
    const Ear ear(workspace);
    workspace.goToSlot({1, 2});
    CHECK(workspace.selectedSlot() == OrderSlot{1, 2});
    CHECK(workspace.shownPlace() == 1);
    CHECK(workspace.cursor() == SlotPosition{1, 7});
    CHECK(workspace.selection() == SlotRect::single({1, 7}));
    CHECK(ear.modeChanges > 0);

    workspace.enterNote(Pitch(60));
    CHECK(rig.noteAt(1, 7));
    CHECK_FALSE(workspace.shownColumn().at(2).has_value());
}

TEST_CASE("a tap on the number of a column selects all of it, and the cursor stays")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    openTwoPatterns(rig);
    workspace.goToSlot({0, 3});
    workspace.tapSlot({10, 5});
    workspace.goToPlace(1);
    CHECK(workspace.shownPlace() == 1);
    CHECK_FALSE(workspace.selectedSlot());
    CHECK(workspace.cursor() == SlotPosition{10, 5});
}

TEST_CASE("a click in the grid leaves the selected pattern alone, and so does a slot that is not in the song")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    workspace.goToSlot({0, 1});
    workspace.tapSlot({lastTrack, 3});
    CHECK(workspace.selectedSlot() == OrderSlot{0, 1});
    workspace.goToSlot({5, 2});
    CHECK(workspace.selectedSlot() == OrderSlot{0, 1});
    CHECK(workspace.cursor() == SlotPosition{lastTrack, 3});
}

TEST_CASE("the selected row stays when playback goes on to the next column")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    openTwoPatterns(rig);
    rig.put(0, 2, PatternBreak{});
    workspace.goToSlot({0, 1});
    workspace.togglePlay();
    rig.playStepByStep(2);
    rig.run(100);
    CHECK(workspace.shownPlace() == 1);
    CHECK(workspace.selectedSlot() == OrderSlot{1, 1});
}

TEST_CASE("opening a song starts afresh")
{
    Rig rig;
    Workspace& workspace = rig.app.workspace;
    workspace.select(SlotRect::spanning({3, 3}, {5, 5}));
    Song song = songWithFourPatterns();
    song.name = "Other";
    REQUIRE(workspace.openSong(song).ok());
    CHECK(rig.app.editor.song().name == "Other");
    CHECK(workspace.cursor() == SlotPosition{});
    CHECK(workspace.selection() == SlotRect::single({}));

    song.order.clear();
    CHECK_FALSE(workspace.openSong(song).ok());
    CHECK(rig.app.editor.song().name == "Other");
}

TEST_CASE("disjoint note edits leave the middle note alone and undo together")
{
    Rig rig;
    auto& w = rig.app.workspace;
    REQUIRE(w.change(addInstrument(Instrument{.name = "Lead", .controls = {}})));
    for (int step : {0, 1, 2})
        rig.put(0, step, noteWith(60, 90));
    rig.app.toggles.set(Toggle::velocityChangesSelection, true);
    CellSelection cells;
    cells.click({2, 0}, false, true);
    w.selectCells(cells);
    const auto before = rig.app.editor.song();
    for (int shift : {1, -1, 3, -3, 5, -5, 12, -12}) {
        w.transpose(shift);
        CHECK(rig.noteAt(0, 0)->pitch == Pitch{60 + shift});
        CHECK(rig.noteAt(0, 1)->pitch == Pitch{60});
        CHECK(rig.noteAt(0, 2)->pitch == Pitch{60 + shift});
        w.undo();
        CHECK(rig.app.editor.song() == before);
    }
    w.setVelocity(Velocity{50});
    w.setOffset(NoteOffset{6}, nullptr);
    w.setGlideAtCursor(true);
    w.setInstrument(InstrumentNumber{2});
    w.setInstrumentOfNotes();
    for (int step : {0, 2}) {
        const auto note = rig.noteAt(0, step);
        REQUIRE(note);
        CHECK(note->velocity == Velocity{50});
        CHECK(note->offset == (step == 0 ? NoteOffset{} : NoteOffset{6}));
        CHECK(note->glide);
        CHECK(note->instrument == InstrumentNumber{2});
    }
    CHECK(*rig.noteAt(0, 1) == noteWith(60, 90));
    w.clear();
    CHECK_FALSE(rig.noteAt(0, 0));
    CHECK_FALSE(rig.noteAt(0, 2));
    CHECK(rig.noteAt(0, 1));
}

TEST_CASE("disjoint cut and paste distinguish holes from selected empty slots")
{
    Rig rig;
    auto& w = rig.app.workspace;
    rig.app.toggles.set(Toggle::pastedGapsErase, true);
    for (int step : {0, 1, 2, 4, 5, 6, 7})
        rig.put(0, step, noteWith(60 + step));
    CellSelection cells;
    cells.select({2, 0, 2, 1}, {2, 0}, true);
    w.selectCells(cells);
    w.cut();
    CHECK_FALSE(rig.noteAt(0, 0));
    CHECK(rig.noteAt(0, 1));
    CHECK_FALSE(rig.noteAt(0, 2));
    w.tapSlot({0, 4});
    w.paste();
    CHECK(rig.at(0, 4) == Slot{noteWith(60)});
    CHECK(rig.at(0, 5) == Slot{noteWith(65)});
    CHECK(rig.at(0, 6) == Slot{noteWith(62)});
    CHECK_FALSE(rig.noteAt(0, 7));
}
