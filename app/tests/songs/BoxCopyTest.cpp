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
} // namespace

TEST_CASE("Ctrl and the middle button clone the box, and Shift and a right drag to the right repeat it")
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
                                            Case{leftButton | Mods::shiftModifier, repeats, Look::repeated},
                                            Case{Mods::rightButtonModifier, repeats, Look::repeated}}) {
        CAPTURE(held);
        BoxRig rig;
        rig.draw({1, 1}, {0, 0});
        rig.press(held, rig.middleOf(OrderSlot{0, 0}));
        rig.mouse.dragTo(rig.middleOf(OrderSlot{0, 0}).translated(6, 0));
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

TEST_CASE("copies of a box can lie on the box itself, and between two columns they get columns of their own")
{
    BoxRig rig;
    rig.draw({1, 1}, {0, 0});
    rig.press(leftButton | Mods::shiftModifier, rig.middleOf(OrderSlot{0, 0}));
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
    rig.press(leftButton | Mods::shiftModifier, rig.middleOf(OrderSlot{0, 0}));
    rig.mouse.dragTo(rig.middleOf(OrderSlot{3, 0}));
    rig.letGo();
    CHECK(rig.app.editor.canUndo());
    rig.app.workspace.removeListener(&ear);
}
