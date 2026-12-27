// How the grid ends Clone and Select, and what waits for them.

#include "Drawing.h"
#include "TestGrid.h"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace iconsequence;
using juce::KeyPress;
using Mods = juce::ModifierKeys;

namespace {
const Note note{.pitch = Pitch{60}};
constexpr SlotPosition source{2, 6}, elsewhere{8, 17};

struct Button {
    std::string name;
    void (Workspace::*press)();
};
const std::vector buttons{Button{"Clone", &Workspace::pressClone}, Button{"Select", &Workspace::pressSelect}};

struct HalfDoneGrid : test::TestGrid {
    explicit HalfDoneGrid(const Button& button)
    {
        put(source, note);
        put(elsewhere, note);
        workspace.copy();
        workspace.select(SlotRect::single(source));
        before = context.editor.snapshot();
        begin(button);
    }
    void begin(const Button& button)
    {
        (workspace.*button.press)();
        REQUIRE(workspace.isHalfDone());
    }
    void checkSongAndSelectionStay() const
    {
        CHECK(context.editor.snapshot() == before);
        CHECK(workspace.selection() == SlotRect::single(source));
    }

    Workspace& workspace = context.workspace;
    std::shared_ptr<const Song> before;
};

const std::vector rightClicks{
    static_cast<int>(Mods::rightButtonModifier),
#if JUCE_MAC
    Mods::leftButtonModifier | Mods::ctrlModifier,
#endif
};
} // namespace

TEST_CASE("Escape ends Clone and Select, also with a key still held")
{
    for (const auto& button : buttons)
        for (const int held : {static_cast<int>(Mods::noModifiers), static_cast<int>(Mods::shiftModifier)}) {
            CAPTURE(button.name);
            CAPTURE(held);
            HalfDoneGrid t{button};
            CHECK(t.grid.keyPressed(KeyPress{KeyPress::escapeKey, Mods{held}, 0}, &t.grid));
            CHECK_FALSE(t.workspace.isHalfDone());
            t.checkSongAndSelectionStay();
            CHECK_FALSE(t.grid.keyPressed(KeyPress{KeyPress::escapeKey}, &t.grid)); // Then it is for somebody else.
        }
}

TEST_CASE("a right click ends Clone and Select and does nothing else")
{
    for (const auto& button : buttons)
        for (const int held : rightClicks)
            for (const auto place : {source, elsewhere, SlotPosition{12, 3}}) {
                CAPTURE(button.name);
                CAPTURE(held);
                CAPTURE(place.track);
                HalfDoneGrid t{button};
                t.finger.held = Mods{held};
                t.finger.press(t.centreOf(place));
                CHECK_FALSE(t.workspace.isHalfDone());
                t.finger.dragTo(t.centreOf({place.track + 1, place.step + 2})); // Nor is it a drag.
                t.finger.release();
                t.checkSongAndSelectionStay();

                t.finger.held = Mods{Mods::leftButtonModifier};
                t.tap(elsewhere);
                CHECK(t.workspace.cursor() == elsewhere);
            }
}

TEST_CASE("the wheel and the keys that edit wait for Clone and Select, and work again after them")
{
    constexpr auto command = Mods::commandModifier;
    for (const auto& button : buttons) {
        CAPTURE(button.name);
        HalfDoneGrid t{button};
        const juce::MouseWheelDetails notch{.deltaX = 0, .deltaY = 1, .isReversed = false, .isSmooth = false,
                                            .isInertial = false};
        t.finger.turnWheel(t.centreOf(elsewhere), notch);
        for (const auto& key : {KeyPress{KeyPress::deleteKey}, KeyPress{'x', command, 0}, KeyPress{'v', command, 0},
                                KeyPress{'a', command, 0}, KeyPress{'z', command, 0}, KeyPress{'y', command, 0}}) {
            CAPTURE(key.getTextDescription());
            CHECK(t.grid.keyPressed(key, &t.grid)); // Nobody else gets it instead.
            CHECK(t.workspace.isHalfDone());
            t.checkSongAndSelectionStay();
        }
        for (const auto& key : {KeyPress{KeyPress::spaceKey}, KeyPress{'z'}, KeyPress{'s', command, 0}}) {
            CAPTURE(key.getTextDescription());
            CHECK_FALSE(t.grid.keyPressed(key, &t.grid)); // For Play, the piano and the song file.
        }

        t.workspace.cancelHalfDone();
        t.finger.turnWheel(t.centreOf(elsewhere), notch);
        CHECK(t.slots().at(elsewhere) != Slot{note});
        t.type(KeyPress{KeyPress::deleteKey});
        CHECK(t.slots().at(source) == Slot{Empty{}});
    }
}
