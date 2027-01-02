#include "TestGrid.h"

#include <doctest/doctest.h>

#include <functional>

using namespace iconsequence;
using Mods = juce::ModifierKeys;

namespace {
constexpr InstrumentNumber chosen{5}, bass{2}, lead{3}, missing{9};
constexpr SlotPosition bassNote{1, 4}, bassStop{1, 8}, leadNote{2, 6}, stopWithoutNote{3, 5}, end{0, 20};
constexpr SlotPosition stopAfterTheEnd{1, 24}, noteWithoutInstrument{4, 2}, empty{6, 10};
constexpr float silent = 0.001f;

SlotGrid notesOfTwoInstruments()
{
    SlotGrid slots;
    slots.at(bassNote) = Note{.pitch = Pitch{48}, .instrument = bass, .velocity = Velocity{70}};
    slots.at(bassStop) = Stop{};
    slots.at({bassNote.track, 12}) = Note{.pitch = Pitch{50}, .instrument = bass};
    slots.at(stopAfterTheEnd) = Stop{};
    slots.at(leadNote) = Note{.pitch = Pitch{72}, .instrument = lead};
    slots.at(stopWithoutNote) = Stop{};
    slots.at(noteWithoutInstrument) = Note{.pitch = Pitch{60}, .instrument = missing};
    slots.at(end) = PatternBreak{};
    return slots;
}

// A song in which somebody has chosen an instrument that plays none of the notes.
struct TappedGrid : test::SevenInstrumentGrid {
    TappedGrid()
    {
        openPattern(notesOfTwoInstruments());
        workspace.setInstrument(chosen);
    }

    InstrumentNumber afterTap(SlotPosition slot)
    {
        workspace.setInstrument(chosen);
        tap(slot);
        return workspace.instrument();
    }

    Workspace& workspace = context.workspace;
};
} // namespace

TEST_CASE("a tap on a note switches to its instrument when the finger lets go")
{
    TappedGrid t;
    t.finger.press(t.centreOf(bassNote));
    CHECK(t.workspace.instrument() == chosen);
    t.finger.release();
    CHECK(t.workspace.instrument() == bass);
    t.tap(leadNote);
    CHECK(t.workspace.instrument() == lead);
    CHECK(t.workspace.nextNote(Pitch{60}).instrument == lead);
}

TEST_CASE("a tap on a stop switches to the instrument of the note that it ends")
{
    TappedGrid t;
    CHECK(t.afterTap(bassStop) == bass);
    t.put({bassNote.track, 6}, Note{.pitch = Pitch{55}, .instrument = lead});
    CHECK(t.afterTap(bassStop) == lead);
}

TEST_CASE("a tap on a stop still finds its note when that has faded out before")
{
    TappedGrid t;
    REQUIRE(t.context.editor.apply(setInstrumentControl(bass, "sustain", 0)).ok());
    REQUIRE(t.context.editor.apply(setInstrumentControl(bass, "decay", 50)).ok());
    CHECK(t.afterTap(bassStop) == bass);
}

TEST_CASE("a tap on a stop changes nothing when a second END on any track lies between it and the note")
{
    for (const int trackOfTheSecond : {bassNote.track, 6}) {
        CAPTURE(trackOfTheSecond);
        TappedGrid t;
        t.put({7, 2}, PatternBreak{});
        CHECK(t.afterTap(bassStop) == bass); // Both come after the end of the pattern.
        t.put({trackOfTheSecond, 6}, PatternBreak{});
        CHECK(t.afterTap(bassStop) == chosen);
    }
}

TEST_CASE("a tap on anything without an instrument of the song leaves the current one")
{
    TappedGrid t;
    for (const auto slot : {empty, end, stopWithoutNote, stopAfterTheEnd, noteWithoutInstrument}) {
        CAPTURE(slot.track);
        CHECK(t.afterTap(slot) == chosen);
        CHECK(t.workspace.cursor() == slot);
    }
}

TEST_CASE("only a tap switches the instrument")
{
    struct Action {
        const char* name;
        std::function<void(TappedGrid&)> act;
    };
#if JUCE_MAC
    constexpr int copying = Mods::leftButtonModifier | Mods::altModifier;
#else
    constexpr int copying = Mods::leftButtonModifier | Mods::ctrlModifier;
#endif
    const Action actions[] = {
        {"a selection box over several notes", [](auto& t) { t.selectBox(bassNote, leadNote); }},
        {"a selection box that begins on an empty slot", [](auto& t) { t.selectBox({0, 2}, {5, 13}); }},
        {"moving a note", [](auto& t) { t.drag(bassNote, empty); }},
        {"moving a stop", [](auto& t) { t.drag(bassStop, empty); }},
        {"a drag that comes back",
         [](auto& t) {
             t.finger.press(t.centreOf(bassNote));
             t.finger.dragTo(t.centreOf(empty));
             t.finger.dragTo(t.centreOf(bassNote));
             t.finger.release();
         }},
        {"copying a note", [](auto& t) { t.dragHolding(copying, bassNote, empty); }},
        {"a right click that erases a note",
         [](auto& t) {
             t.workspace.select(SlotRect::single(empty));
             t.pressRight(bassNote);
             t.finger.release();
         }},
        {"a right click that places a copy",
         [](auto& t) {
             t.workspace.select(SlotRect::single(bassNote));
             t.pressRight(empty);
             t.finger.release();
         }},
        {"a vertical right drag",
         [](auto& t) {
             t.pressRight(bassNote);
             t.finger.dragTo(t.centreOf(bassNote).translated(0, -60));
             t.finger.release();
         }},
        {"a note cloned with the middle button",
         [](auto& t) {
             t.pressMiddle(bassNote);
             t.finger.dragTo(t.centreOf({bassNote.track, 7}));
             t.finger.release();
         }},
        {"a horizontal right drag",
         [](auto& t) {
             t.pressRight(bassNote);
             t.finger.dragTo(t.centreOf({bassNote.track, 7}));
             t.finger.release();
         }},
        {"the wheel",
         [](auto& t) {
             t.workspace.select(SlotRect::single(bassNote));
             t.finger.turnWheel(t.centreOf(bassNote), {.deltaX = 0, .deltaY = 1, .isReversed = false, .isSmooth = true,
                                                       .isInertial = false});
         }},
        {"the arrow keys",
         [](auto& t) {
             t.workspace.select(SlotRect::single({bassNote.track, bassNote.step - 1}));
             t.type(juce::KeyPress{juce::KeyPress::rightKey});
             REQUIRE(t.workspace.cursor() == bassNote);
         }},
        {"the Step buttons",
         [](auto& t) {
             t.workspace.select(SlotRect::single({bassNote.track, bassNote.step - 1}));
             t.workspace.letGo(t.workspace.pressStep(1));
             REQUIRE(t.workspace.cursor() == bassNote);
         }},
        {"the number of a track",
         [](auto& t) {
             t.finger.press(t.grid.slotPlaces().trackLabel(bassNote.track).getCentre());
             t.finger.release();
         }},
        {"the song that plays",
         [](auto& t) {
             t.workspace.togglePlay();
             CHECK(t.listen(44100) > silent);
             REQUIRE(t.workspace.playhead().step > leadNote.step);
         }},
    };
    for (const auto& [name, act] : actions) {
        CAPTURE(juce::String{name});
        TappedGrid t;
        act(t);
        CHECK(t.workspace.instrument() == chosen);
    }
}

TEST_CASE("a note that is cloned after a click keeps the instrument that was chosen in between")
{
    TappedGrid t;
    t.tap(bassNote);
    t.workspace.setInstrument(chosen);
    t.finger.press(t.centreOf(bassNote), 200);
    t.finger.dragTo(t.centreOf(empty));
    t.finger.release();
    REQUIRE(t.slots().at(empty) == t.slots().at(bassNote));
    CHECK(t.workspace.instrument() == chosen);
}

TEST_CASE("a tap on a glide note switches to its own instrument, whose colour it shows")
{
    TappedGrid t;
    constexpr SlotPosition glideNote{bassNote.track, 6};
    t.put(glideNote, Note{.pitch = Pitch{55}, .instrument = lead, .glide = true});
    CHECK(t.afterTap(glideNote) == lead);
    CHECK(t.afterTap(bassNote) == bass);
}

TEST_CASE("a click with a key held leaves the instrument until a plain tap")
{
    const auto keys = {
        Mods::shiftModifier, Mods::altModifier, Mods::ctrlModifier,
#if JUCE_MAC
        Mods::commandModifier,
#endif
    };
    for (const auto key : keys) {
        CAPTURE(static_cast<int>(key));
        TappedGrid t;
        t.workspace.select(SlotRect::single(empty));
        t.finger.held = Mods{Mods::leftButtonModifier | key};
        t.tap(bassNote);
        if (key == Mods::shiftModifier) {
            CHECK(t.workspace.selection() == SlotRect::spanning(empty, bassNote));
        } else if (key == Mods::commandModifier) {
            CHECK(t.workspace.selectedCells().contains(empty.step, empty.track));
            CHECK(t.workspace.selectedCells().contains(bassNote.step, bassNote.track));
        } else if (key == Mods::ctrlModifier) {
            CHECK(t.slots().at(empty) == t.slots().at(bassNote));
            CHECK(t.workspace.selection() == SlotRect::single(empty));
        } else {
            CHECK(t.workspace.selection() == SlotRect::single(bassNote));
        }
        CHECK(t.workspace.instrument() == chosen);
        t.finger.held = Mods{Mods::leftButtonModifier};
        t.tap(bassNote);
        CHECK(t.workspace.selection() == SlotRect::single(bassNote));
        if (key == Mods::shiftModifier) {
            CHECK(t.workspace.instrument() == chosen); // First tap collapses a box containing several notes.
            t.tap(bassNote);
        }
        CHECK(t.workspace.instrument() == bass);
    }
}

TEST_CASE("a click on one of several selected notes leaves the instrument, and the next one switches")
{
    TappedGrid t;
    SUBCASE("in a selection box")
    {
        t.selectBox(bassNote, leadNote);
    }
    SUBCASE("when everything is selected")
    {
        t.workspace.selectAll();
    }
    t.tap(leadNote);
    CHECK(t.workspace.selection() == SlotRect::single(leadNote));
    CHECK(t.workspace.instrument() == chosen);
    t.tap(leadNote);
    CHECK(t.workspace.instrument() == lead);
}

TEST_CASE("a click on the only selected note, or beside several, switches the instrument")
{
    TappedGrid t;
    SUBCASE("the only note in a selection box")
    {
        t.selectBox({leadNote.track, leadNote.step - 1}, leadNote);
        REQUIRE(t.workspace.selection() != SlotRect::single(leadNote));
    }
    SUBCASE("a note beside the selection")
    {
        t.workspace.select(SlotRect::wholeTrack(bassNote.track));
    }
    t.tap(leadNote);
    CHECK(t.workspace.instrument() == lead);
}

TEST_CASE("a tap switches the instrument while the song plays")
{
    TappedGrid t;
    t.workspace.togglePlay();
    t.listen(4096);
    REQUIRE(t.workspace.isPlaying());
    t.tap(bassNote);
    CHECK(t.workspace.instrument() == bass);
}

TEST_CASE("switching the instrument is no step for Undo, and Undo does not switch it back")
{
    TappedGrid t;
    t.tap(bassNote);
    CHECK_FALSE(t.context.editor.canUndo());
    CHECK_FALSE(t.context.editor.hasUnsavedChanges());

    t.workspace.transpose(12);
    t.tap(leadNote);
    t.workspace.undo();
    t.settle();
    CHECK(t.slots() == notesOfTwoInstruments());
    CHECK(t.workspace.instrument() == lead);
}

TEST_CASE("switching the instrument makes no sound of its own")
{
    TappedGrid t;
    t.context.toggles.set(Toggle::hearTappedNote, false);
    t.tap(bassNote);
    REQUIRE(t.workspace.instrument() == bass);
    CHECK(t.listen(20000) < silent);
}

TEST_CASE("with its switch off, a tap leaves the current instrument and does the rest as before")
{
    TappedGrid t;
    t.context.toggles.set(Toggle::tapSwitchesInstrument, false);
    for (const auto slot : {leadNote, bassStop, bassNote})
        CHECK(t.afterTap(slot) == chosen);
    CHECK(t.workspace.cursor() == bassNote);
    CHECK(t.workspace.selection() == SlotRect::single(bassNote));
    CHECK(t.workspace.velocity() == Velocity{70});
}
