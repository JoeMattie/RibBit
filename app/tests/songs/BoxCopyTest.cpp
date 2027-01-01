// Cloning and repeating all patterns in the box at once.

#include "BoxRig.h"

using namespace iconsequence;
using songs::PatternBlock;
using test::BoxRig;
using test::SeenBox;
using Look = songs::BlockFrame::Look;
using Mods = juce::ModifierKeys;

namespace {
const std::string asBefore = "00/01/02 03/04 05/--/06/07 08";
constexpr int leftButton = Mods::leftButtonModifier;

juce::Point<float> borderBefore(BoxRig& rig, OrderSlot slot)
{
    return rig.middleOf(slot).translated(-0.5f * songs::SlotBox::width, 0);
}

void liftAndRepeat(BoxRig& rig)
{
    const auto start = rig.middleOf(OrderSlot{0, 0});
    rig.press(leftButton, start);
    rig.mouse.dragTo(start.translated(6, 0));
    rig.mouse.held = Mods{leftButton | Mods::shiftModifier};
}
} // namespace

TEST_CASE("Ctrl and the middle button clone the box, and Shift repeats it")
{
    struct Case {
        int held;
        const char* order;
        Look look;
    };
    const auto* clones = "00/01/02 03/04 09/10/06/07 11/12";
    const auto* repeats = "00/01/02 03/04 00/01/06/07 03/04";
    for (const auto& [held, order, look] : {Case{leftButton | Mods::ctrlModifier, clones, Look::cloned},
                                            Case{Mods::middleButtonModifier, clones, Look::cloned},
                                            Case{leftButton | Mods::shiftModifier, repeats, Look::repeated}}) {
        CAPTURE(held);
        BoxRig rig;
        rig.draw({1, 1}, {0, 0});
        if (look == Look::repeated)
            liftAndRepeat(rig);
        else
            rig.press(held, rig.middleOf(OrderSlot{0, 0}));
        rig.mouse.dragTo(rig.middleOf(OrderSlot{2, 0}));
        CHECK(rig.box() == SeenBox{{{2, 3}, 0, 1}, look});
        CHECK(rig.boxesInView() == "00/01/02 03/04 __/01/06/07 03/04"); // A clone gets its number with the drop.
        CHECK(rig.order() == asBefore);
        rig.letGo();
        CHECK(rig.order() == order);
        CHECK(rig.box() == SeenBox{{{2, 3}, 0, 1}, Look::done});
        CHECK(rig.selected() == "1"); // The column on screen stays.
        rig.undo();
        CHECK(rig.order() == asBefore);
        CHECK(rig.box() == SeenBox{{{0, 1}, 0, 1}, Look::done});
        CHECK_FALSE(rig.app.editor.canUndo());
    }
}

TEST_CASE("the keys count at any moment of a drag of the box")
{
    BoxRig rig;
    rig.draw({1, 1}, {0, 0});
    rig.press(leftButton, rig.middleOf(OrderSlot{0, 0}));
    rig.mouse.dragTo(rig.middleOf(OrderSlot{2, 0}));
    CHECK(rig.box()->look == Look::moved);
    CHECK(rig.boxesInView() == "--/--/02 -- __/01/06/07 03/04");
    rig.strip.modifierKeysChanged(Mods{leftButton | Mods::shiftModifier});
    CHECK(rig.box()->look == Look::repeated);
    CHECK(rig.boxesInView() == "00/01/02 03/04 __/01/06/07 03/04");
    rig.strip.modifierKeysChanged(Mods{leftButton | Mods::ctrlModifier});
    CHECK(rig.box()->look == Look::cloned);
    rig.strip.modifierKeysChanged(Mods{leftButton});
    CHECK(rig.box()->look == Look::moved);
    rig.letGo();
    CHECK(rig.order() == "--/--/02 00/01/06/07 03/04");
}

TEST_CASE("a key that is pressed at an edge of the grid copies the box as if it had been down before reaching the edge")
{
    for (const auto& [from, to] : {std::pair{OrderSlot{2, 2}, OrderSlot{2, 0}}, {OrderSlot{1, 1}, OrderSlot{1, 3}},
                                   {OrderSlot{2, 2}, OrderSlot{0, 2}}, {OrderSlot{1, 1}, OrderSlot{6, 1}}})
        for (const int key : {int{Mods::shiftModifier}, int{Mods::ctrlModifier}}) {
            CAPTURE(to.place);
            CAPTURE(to.row);
            CAPTURE(key);
            const auto orderAfter = [&, start = from, end = to](bool beforeMovingToEdge) {
                BoxRig rig;
                rig.draw({2, 2}, {1, 1});
                rig.press(leftButton, rig.middleOf(start));
                rig.mouse.dragTo(rig.middleOf(start).translated(6, 0));
                if (beforeMovingToEdge)
                    rig.mouse.held = Mods{leftButton | key};
                rig.mouse.dragTo(rig.middleOf(end));
                rig.mouse.held = Mods{leftButton | key};
                rig.strip.modifierKeysChanged(rig.mouse.held);
                CHECK(rig.box()->look == (key == Mods::shiftModifier ? Look::repeated : Look::cloned));
                rig.letGo();
                return rig.order();
            };
            const auto wanted = orderAfter(true);
            CHECK(wanted != asBefore);
            CHECK(orderAfter(false) == wanted);
        }
}

TEST_CASE("copies of a box can lie on the box itself, and between two columns they get columns of their own")
{
    BoxRig rig;
    rig.draw({1, 1}, {0, 0});
    liftAndRepeat(rig);
    SUBCASE("on itself")
    {
        rig.mouse.dragTo(rig.middleOf(OrderSlot{1, 0}));
        rig.letGo();
        CHECK(rig.order() == "00/01/02 00/01 03/04/06/07 08");
        CHECK(rig.box() == SeenBox{{{1, 2}, 0, 1}, Look::done});
    }
    SUBCASE("between two columns")
    {
        rig.mouse.dragTo(borderBefore(rig, {1, 1}));
        CHECK_FALSE(rig.box());
        rig.letGo();
        CHECK(rig.order() == "00/01/02 --/00/01 --/03/04 03/04 05/--/06/07 08");
        CHECK(rig.box() == SeenBox{{{1, 2}, 1, 2}, Look::done});
    }
    SUBCASE("where it began")
    {
        rig.mouse.dragTo(rig.middleOf(OrderSlot{1, 0}));
        rig.mouse.dragTo(rig.middleOf(OrderSlot{0, 0}));
        rig.letGo();
        CHECK(rig.order() == asBefore);
        CHECK_FALSE(rig.app.editor.canUndo());
    }
}

TEST_CASE("in a song that is as long as it can be, a box still finds room on columns, but not between them")
{
    for (const int columns : {mostOrderEntries - 1, mostOrderEntries}) {
        CAPTURE(columns);
        std::vector<test::ColumnNumbers> song(static_cast<std::size_t>(columns), {4});
        song[0] = {0, 1};
        song[1] = {2, 3};
        BoxRig rig{song};
        rig.draw({1, 1}, {0, 0});
        const auto before = rig.order();
        const auto go = [&](juce::Point<float> to) {
            liftAndRepeat(rig);
            rig.mouse.dragTo(to);
        };
        go(borderBefore(rig, {3, 0}));
        CHECK_FALSE(rig.box());
        rig.letGo();
        CHECK(rig.order() == before);
        CHECK(rig.box() == SeenBox{{{0, 1}, 0, 1}, Look::done});
        CHECK_FALSE(rig.app.editor.canUndo());
        go(rig.middleOf(OrderSlot{2, 0}));
        CHECK(rig.box() == SeenBox{{{2, 3}, 0, 1}, Look::repeated});
        rig.letGo();
        CHECK(rig.order().starts_with("00/01 02/03 00/01 02/03 04 04"));
        CHECK(rig.app.editor.song().order.size() == song.size());
    }
}

TEST_CASE("a pattern that is in the box twice becomes one new pattern, and the old one keeps its notes")
{
    BoxRig rig{{{0, 1}, {0, 2}}};
    const auto before = *rig.app.editor.song().findPattern(test::numbered(0));
    rig.draw({1, 1}, {0, 0});
    rig.press(Mods::middleButtonModifier, rig.middleOf(OrderSlot{0, 0}));
    rig.mouse.dragTo(rig.middleOf(OrderSlot{2, 0}));
    rig.letGo();
    CHECK(rig.order() == "00/01 00/02 03/04 03/05");
    CHECK(rig.app.editor.song().findPattern(test::numbered(3))->slots == before.slots);
}

TEST_CASE("without enough free numbers a clone of the box changes nothing and says why, and a repeat needs none")
{
    std::vector<test::ColumnNumbers> columns;
    for (int number = 0; number < mostPatterns - 4; number += 4)
        columns.push_back({number, number + 1, number + 2, number + 3});
    columns.push_back({mostPatterns - 4, mostPatterns - 3, mostPatterns - 2}); // So one number is free.
    BoxRig rig{columns};
    struct Said final : Workspace::Listener {
        void messageToShow(const juce::String& text) override { last = text; }
        juce::String last;
    } ear;
    rig.app.workspace.addListener(&ear);
    const auto before = rig.order();
    rig.draw({1, 1}, {0, 0});
    rig.press(Mods::middleButtonModifier, rig.middleOf(OrderSlot{0, 0}));
    rig.mouse.dragTo(rig.middleOf(OrderSlot{3, 0}));
    CHECK_FALSE(rig.box()); // Nothing says that it would land there.
    rig.letGo();
    CHECK(rig.order() == before);
    CHECK_FALSE(rig.app.editor.canUndo());
    CHECK(ear.last == "A song can have 1000 patterns at most.");
    liftAndRepeat(rig);
    rig.mouse.dragTo(rig.middleOf(OrderSlot{3, 0}));
    rig.letGo();
    CHECK(rig.app.editor.canUndo());
    rig.app.workspace.removeListener(&ear);
}

TEST_CASE("a right drag from outside a box erases before empty columns close up")
{
    BoxRig rig;
    rig.draw({1, 1}, {0, 0});
    rig.press(Mods::rightButtonModifier, rig.middleOf(OrderSlot{2, 0}));
    rig.mouse.dragTo(rig.middleOf(OrderSlot{0, 0}));
    rig.letGo();
    CHECK(rig.order() == "--/--/02 --/--/06/07");
    rig.undo();
    CHECK(rig.order() == asBefore);
}

TEST_CASE("mouse right click clears one pattern before repeating the selected block")
{
    BoxRig rig;
    rig.draw({1, 1}, {0, 0});
    rig.press(Mods::rightButtonModifier, rig.middleOf(OrderSlot{2, 0}));
    CHECK(rig.order() == asBefore);
    rig.letGo();
    const auto cleared = "00/01/02 03/04 --/--/06/07 08";
    CHECK(rig.order() == cleared);
    CHECK(rig.box() == SeenBox{{{0, 1}, 0, 1}, Look::done});
    rig.press(Mods::rightButtonModifier, rig.middleOf(OrderSlot{2, 0}));
    rig.letGo();
    CHECK(rig.order() == "00/01/02 03/04 00/01/06/07 03/04");
    CHECK(rig.box() == SeenBox{{{2, 3}, 0, 1}, Look::done});
    rig.undo();
    CHECK(rig.order() == cleared);
    rig.undo();
    CHECK(rig.order() == asBefore);
    CHECK(rig.box() == SeenBox{{{0, 1}, 0, 1}, Look::done});
}

TEST_CASE("mouse right click follows the box when deleting an earlier column")
{
    BoxRig rig{{{-1, 5}, {0}, {1, 2}, {3, 4}, {5}}};
    rig.draw({3, 1}, {2, 1});
    const auto before = rig.order();
    const auto target = rig.middleOf(OrderSlot{0, 1});
    rig.press(Mods::rightButtonModifier, target);
    rig.letGo();
    CHECK(rig.box() == SeenBox{{{1, 2}, 1, 1}, Look::done});
    CHECK(rig.order() == "00 01/02 03/04 05");
    rig.undo();
    CHECK(rig.order() == before);
    CHECK(rig.box() == SeenBox{{{2, 3}, 1, 1}, Look::done});
}
