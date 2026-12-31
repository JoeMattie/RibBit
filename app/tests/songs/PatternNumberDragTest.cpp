// A drag of a pattern with the pen button that begins up or down: the slot plays another pattern then.

#include "SongRig.h"

using namespace iconsequence;
using test::ColumnNumbers;
using test::SongRig;
using Columns = std::vector<ColumnNumbers>;
using Mods = juce::ModifierKeys;

namespace {
constexpr int left = Mods::leftButtonModifier, right = Mods::rightButtonModifier, shift = Mods::shiftModifier;
constexpr int none = -1;
constexpr OrderSlot from{1, 1};
const Columns three{{0, 1}, {4, 5}, {8, none, 9}};

struct DragRig : SongRig {
    explicit DragRig(const Columns& columns = three) : SongRig(columns) {}

    void press(OrderSlot slot = from, int keys = 0)
    {
        mouse.held = Mods{right | keys};
        mouse.usePen();
        start = middleOf(slot);
        mouse.press(start);
    }
    // So many units above the place where the button went down
    void dragUp(float units, int keys = 0)
    {
        mouse.held = Mods{right | keys};
        mouse.dragTo(start.translated(0, -units));
    }
    void letGo()
    {
        mouse.release();
        mouse.held = Mods{left};
        deliverChanges();
    }
    int numberInView(OrderSlot slot = from) { return slotInView(slot).number.value_or(none); }

    juce::Point<float> start;
};
} // namespace

TEST_CASE("a pen drag up or down changes the number of a pattern, eight units for each")
{
    for (const auto& [up, number] : {std::pair{7.0f, 5}, {8.0f, 6}, {15.0f, 6}, {16.0f, 7}, {40.0f, 10}, {-7.0f, 5},
                                     {-8.0f, 4}, {-16.0f, 3}, {-40.0f, 0}, {-200.0f, 0}}) {
        CAPTURE(up);
        DragRig rig;
        rig.press();
        rig.dragUp(up);
        CHECK(rig.numberInView() == number); // At once,
        CHECK(rig.order() == "00/01 04/05 08/--/09");
        CHECK(rig.selected() == "1"); // and the rest when the button is let go.
        rig.letGo();
        CHECK(rig.numberInView() == number);
        CHECK(rig.order() == "00/01 04/" + test::orderAsText(test::songWithColumns({{number}})) + " 08/--/09");
        CHECK(rig.selected() == (number == 5 ? "1" : "2:2"));
        CHECK(rig.app.editor.canUndo() == (number != 5));
        if (number == 5)
            continue;
        rig.undo();
        CHECK(rig.order() == "00/01 04/05 08/--/09");
        CHECK_FALSE(rig.app.editor.canUndo());
    }
}

TEST_CASE("with Shift the number goes in tens, from where the key was pressed, and stops at 0 and 999")
{
    DragRig rig(Columns{{0}, {4, 500}});
    rig.press();
    rig.dragUp(16);
    CHECK(rig.numberInView() == 502);
    rig.dragUp(16, shift);
    CHECK(rig.numberInView() == 502);
    rig.dragUp(32, shift);
    CHECK(rig.numberInView() == 522);
    rig.dragUp(24, shift);
    CHECK(rig.numberInView() == 512);
    rig.dragUp(24);
    CHECK(rig.numberInView() == 512);
    rig.dragUp(32);
    CHECK(rig.numberInView() == 513);
    rig.dragUp(-1000, shift);
    CHECK(rig.numberInView() == 0);
    rig.dragUp(1000, shift);
    CHECK(rig.numberInView() == 999);
    rig.letGo();
    CHECK(rig.order() == "00 04/999");
}

TEST_CASE("Shift can be held from the beginning of a pen drag up")
{
    DragRig rig;
    rig.press(from, shift);
    rig.dragUp(16, shift);
    rig.letGo();
    CHECK(rig.order() == "00/01 04/25 08/--/09");
}

TEST_CASE("coming back to the first number, or Escape, changes nothing and takes nothing out")
{
    DragRig rig;
    rig.press();
    rig.dragUp(24);
    REQUIRE(rig.numberInView() == 8);
    SUBCASE("back") { rig.dragUp(0); }
    SUBCASE("Escape") { rig.type(juce::KeyPress{juce::KeyPress::escapeKey}); }
    CHECK(rig.numberInView() == 5);
    rig.letGo();
    CHECK(rig.order() == "00/01 04/05 08/--/09");
    CHECK(rig.selected() == "1");
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("when the release is the first that tells of a way, it decides like a drag and takes nothing out")
{
    struct Way {
        juce::Point<float> way;
        const char* order;
    };
    constexpr float slot = songs::SlotBox::width;
    for (const auto& [way, order] :
         {Way{{0, -8}, "00/01 04/06 08/--/09"}, Way{{0, 8}, "00/01 04/04 08/--/09"},
          Way{{0, 200}, "00/01 04/00 08/--/09"}, // Outside its slot, too
          Way{{8, 0}, "00/01 04/05 08/--/09"}, Way{{slot, 0}, "00/01 04/05 08/05/09"},
          Way{{-8, 0}, "00/01 04/05 08/--/09"}, Way{{3, -3}, "00/01 04 08/--/09"}}) { // The last one is a click.
        CAPTURE(way.x);
        CAPTURE(way.y);
        DragRig rig;
        rig.press();
        rig.mouse.releaseAt(rig.start + way);
        rig.deliverChanges();
        CHECK(rig.order() == order);
    }
    DragRig rig; // On a Mac, a click with Ctrl is a right click, too.
    rig.mouse.held = Mods{left | Mods::ctrlModifier};
    rig.mouse.press(rig.middleOf(from));
    rig.mouse.releaseAt(rig.middleOf(from).translated(0, -8));
    rig.deliverChanges();
    CHECK(rig.order() == "00/01 04/05 08/--/09");
}

TEST_CASE("the first way of a pen drag decides, and it stays")
{
    DragRig rig;
    rig.press();
    SUBCASE("up, and then to another slot")
    {
        rig.dragUp(8);
        rig.mouse.dragTo(rig.middleOf(OrderSlot{2, 0}));
        CHECK(rig.numberInView() > 5);
        rig.mouse.dragTo(rig.start.translated(60, -8));
        rig.letGo();
        CHECK(rig.order() == "00/01 04/06 08/--/09");
    }
    SUBCASE("to the right, and then up")
    {
        rig.mouse.dragTo(rig.start.translated(6, 0));
        rig.mouse.dragTo(rig.middleOf(OrderSlot{2, 1}));
        rig.letGo();
        CHECK(rig.order() == "00/01 04/05 08/05/09");
    }
    SUBCASE("to the left, and then up")
    {
        rig.mouse.dragTo(rig.start.translated(-6, 0));
        rig.dragUp(24);
        CHECK(rig.numberInView() == 5);
        rig.letGo();
        CHECK_FALSE(rig.app.editor.canUndo());
    }
}

TEST_CASE("on an empty slot and on the number of a column, a pen drag up or down does nothing")
{
    for (const bool isOnNumber : {false, true}) {
        CAPTURE(isOnNumber);
        DragRig rig;
        rig.press({2, 1});
        if (isOnNumber) {
            rig.mouse.release();
            rig.undo(); // The press on the empty slot was a right click.
            rig.start = rig.middleOf(1);
            rig.mouse.press(rig.start);
        }
        const auto before = rig.order();
        const bool couldUndo = rig.app.editor.canUndo();
        rig.dragUp(-24);
        rig.letGo();
        CHECK(rig.order() == before);
        CHECK(rig.app.editor.canUndo() == couldUndo);
    }
}

TEST_CASE("a number that the song has not used yet is an empty pattern, and one that it has brings its notes")
{
    DragRig rig;
    rig.press();
    rig.dragUp(8);
    rig.letGo();
    REQUIRE(rig.order() == "00/01 04/06 08/--/09");
    CHECK(rig.app.editor.song().findPattern(patternWithNumber(6))->slots == Pattern{}.slots);
    rig.press();
    rig.dragUp(-8);
    rig.letGo();
    CHECK(rig.order() == "00/01 04/05 08/--/09");
    CHECK(rig.app.editor.song().patterns.size() == 7); // Nothing went.
}

TEST_CASE("while the song plays, the music goes on, and with Loop the screen stays where it is")
{
    for (const bool loops : {false, true}) {
        CAPTURE(loops);
        DragRig rig;
        rig.app.workspace.setLooping(loops);
        rig.app.workspace.togglePlay();
        rig.runSteps(3);
        rig.press();
        rig.dragUp(16);
        rig.runSteps(1);
        CHECK(rig.numberInView() == 7);
        rig.letGo();
        CHECK(rig.order() == "00/01 04/07 08/--/09");
        CHECK(rig.selected() == (loops ? "1" : "2:2"));
        rig.runSteps(1);
        CHECK(rig.app.workspace.playhead().place == 0);
        CHECK(rig.app.workspace.playhead().step == 4);
    }
}
