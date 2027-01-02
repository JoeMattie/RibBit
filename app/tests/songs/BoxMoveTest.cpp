// Dragging the box around several patterns by one of them.

#include "BoxRig.h"

using namespace iconsequence;
using songs::PatternBlock;
using test::BoxRig;
using test::SeenBox;
using Look = songs::BlockFrame::Look;

namespace {
const std::string asBefore = "00/01/02 03/04 05/--/06/07 08";
const PatternBlock middleBox{{0, 2}, 1, 2}; // 1, 2, 4 and 6, with two empty slots

// Where this column meets the one before it.
juce::Point<float> borderBefore(BoxRig& rig, OrderSlot slot)
{
    return rig.middleOf(slot).translated(-0.5f * songs::SlotBox::width, 0);
}
} // namespace

TEST_CASE("a box that is dragged by one of its patterns moves all of them, and its gaps leave what they land on")
{
    BoxRig rig;
    rig.draw({2, 2}, {0, 1});
    rig.press(juce::ModifierKeys::leftButtonModifier, rig.middleOf(OrderSlot{1, 1}));
    rig.mouse.dragTo(rig.middleOf(OrderSlot{2, 1}));
    CHECK(rig.box() == SeenBox{{{1, 3}, 1, 2}, Look::moved});
    CHECK(rig.boxesInView() == "00 03/01/02 05/__/--/07 08/--/06"); // As it will be, with the pressed one in hand.
    CHECK(rig.order() == asBefore);
    rig.letGo();
    CHECK(rig.order() == "00 03/01/02 05/04/--/07 08/--/06");
    CHECK(rig.box() == SeenBox{{{1, 3}, 1, 2}, Look::done});
    CHECK(rig.deleteSays() == "DELETE BOX");

    rig.drag(OrderSlot{3, 2}, OrderSlot{2, 2}); // Again, and back.
    CHECK(rig.order() == asBefore);
    CHECK(rig.box() == SeenBox{middleBox, Look::done});
}

TEST_CASE("each pattern of a box replaces what it lands on, and columns that are empty then go")
{
    struct Case {
        OrderSlot corner, opposite, from, to;
        const char* order;
        PatternBlock box;
    };
    for (const auto& [corner, opposite, from, to, order, box] :
         {Case{{1, 1}, {0, 0}, {0, 0}, {2, 0}, "--/--/02 00/01/06/07 03/04", {{1, 2}, 0, 1}},
          Case{{2, 3}, {2, 2}, {2, 3}, {2, 1}, "00/01/02 03/04 06/07 08", {{2, 2}, 0, 1}},
          Case{{3, 0}, {2, 0}, {3, 0}, {1, 0}, "05/01/02 08/04 --/--/06/07", {{0, 1}, 0, 0}},
          Case{{1, 1}, {0, 0}, {0, 0}, {4, 0}, "--/--/02 05/--/06/07 08 00/01 03/04", {{3, 4}, 0, 1}}}) {
        CAPTURE(order);
        BoxRig rig;
        rig.draw(corner, opposite);
        const auto before = rig.box();
        rig.drag(from, to);
        CHECK(rig.order() == order);
        CHECK(rig.box() == SeenBox{box, Look::done});
        rig.undo();
        CHECK(rig.order() == asBefore);
        CHECK(rig.box() == before);
        CHECK_FALSE(rig.app.editor.canUndo());
        rig.redo();
        CHECK(rig.order() == order);
        CHECK(rig.box() == SeenBox{box, Look::done});
    }
}

TEST_CASE("the whole box stops at the edges, with its empty slots, and slides along them")
{
    for (const auto& [from, to, box, order] :
         {std::tuple{OrderSlot{2, 2}, OrderSlot{0, 0}, PatternBlock{{0, 2}, 0, 1}, "01/02 04 05/06/--/07 08"},
          {OrderSlot{0, 1}, OrderSlot{0, 3}, PatternBlock{{0, 2}, 2, 3}, "00/--/01/02 03/--/04 05/--/--/06 08"}}) {
        CAPTURE(order);
        BoxRig rig;
        rig.draw({2, 2}, {0, 1});
        rig.drag(from, to);
        CHECK(rig.order() == order);
        CHECK(rig.box() == SeenBox{box, Look::done});
    }
}

TEST_CASE("a key that is let go before the button changes nothing about where a box lands, at each edge of the grid")
{
    using Mods = juce::ModifierKeys;
    struct Case {
        const char* edge;
        OrderSlot from, to;
        const char* order;
    };
    for (const auto& [edge, from, to, order] :
         {Case{"top", {2, 2}, {2, 0}, "00/01/02 04 05/06/--/07 08"},
          Case{"bottom", {1, 1}, {1, 3}, "00/01/02 03/--/04 05/--/--/06 08"},
          Case{"left", {2, 2}, {0, 2}, "00/04/02 03/--/06 05/--/--/07 08"},
          Case{"right", {1, 1}, {6, 1}, "00/01/02 03 05/--/--/07 08 --/04 --/--/06"}})
        for (const int key : {0, int{Mods::shiftModifier}, int{Mods::ctrlModifier}})
            for (const bool beforeMovingToEdge : {true, false}) {
                CAPTURE(edge);
                CAPTURE(key);
                CAPTURE(beforeMovingToEdge);
                BoxRig rig;
                rig.draw({2, 2}, {1, 1});
                const auto hold = [&](int keys) {
                    rig.mouse.held = Mods{Mods::leftButtonModifier | keys};
                    rig.strip.modifierKeysChanged(rig.mouse.held);
                };
                rig.press(Mods::leftButtonModifier, rig.middleOf(from));
                rig.mouse.dragTo(rig.middleOf(from).translated(6, 0));
                if (beforeMovingToEdge)
                    hold(key);
                rig.mouse.dragTo(rig.middleOf(to));
                hold(key);
                hold(0);
                CHECK(rig.box()->look == Look::moved);
                rig.letGo();
                CHECK(rig.order() == order);
            }
}

TEST_CASE("between two columns, a box gets columns of its own")
{
    BoxRig rig;
    rig.draw({1, 1}, {0, 0});
    rig.press(juce::ModifierKeys::leftButtonModifier, rig.middleOf(OrderSlot{1, 0}));
    rig.mouse.dragTo(borderBefore(rig, {3, 0}));
    CHECK_FALSE(rig.box()); // The line shows it.
    CHECK(rig.boxesInView() == "--/--/02 -- 05/--/06/07 08");
    rig.letGo();
    CHECK(rig.order() == "--/--/02 05/--/06/07 00/01 03/04 08");
    CHECK(rig.box() == SeenBox{{{2, 3}, 0, 1}, Look::done});
    rig.undo();
    CHECK(rig.order() == asBefore);
}

TEST_CASE("a drop that gives the same song changes nothing")
{
    BoxRig rig;
    rig.draw({3, 0}, {2, 3}); // Two whole columns
    const auto before = rig.box();
    for (const int place : {2, 3, 4}) {
        CAPTURE(place);
        rig.press(juce::ModifierKeys::leftButtonModifier, rig.middleOf(OrderSlot{2, 0}));
        rig.mouse.dragTo(borderBefore(rig, {place, 0}));
        rig.letGo();
        CHECK(rig.order() == asBefore);
        CHECK(rig.box() == before);
        CHECK_FALSE(rig.app.editor.canUndo());
    }
}

TEST_CASE("the music goes along when a column moves past others with the same patterns")
{
    for (const bool isBox : {true, false}) {
        CAPTURE(isBox);
        const test::ColumnNumbers column = isBox ? test::ColumnNumbers{0, 1} : test::ColumnNumbers{0};
        BoxRig rig({column, column, column, {2}});
        const auto before = rig.order();
        rig.app.workspace.togglePlay();
        rig.runSteps(3);
        if (isBox)
            rig.draw({0, 1}, {0, 0});
        rig.press(juce::ModifierKeys::leftButtonModifier, rig.middleOf(OrderSlot{0, 0}));
        rig.mouse.dragTo(borderBefore(rig, {3, 0}));
        rig.letGo();
        rig.runSteps(1);
        CHECK(rig.order() == before);
        CHECK(rig.app.workspace.playhead().place == 2);
        CHECK(rig.selected().substr(0, 1) == "3");
        rig.undo();
        rig.runSteps(1);
        CHECK(rig.app.workspace.playhead().place == 0);
    }
}

TEST_CASE("a box with one pattern moves with its gap")
{
    BoxRig rig;
    rig.draw({1, 1}, {1, 2});
    REQUIRE(rig.box() == SeenBox{{{1, 1}, 1, 2}, Look::done});
    rig.drag(OrderSlot{1, 1}, OrderSlot{0, 1});
    CHECK(rig.order() == "00/04/02 03 05/--/06/07 08");
    CHECK(rig.box() == SeenBox{{{0, 0}, 1, 2}, Look::done});
}

TEST_CASE("a pattern beside the box swaps alone and a gap inside moves the box")
{
    BoxRig rig;
    rig.draw({2, 2}, {0, 1});
    SUBCASE("beside it")
    {
        rig.drag(OrderSlot{0, 0}, OrderSlot{1, 0});
        CHECK(rig.order() == "03/01/02 00/04 05/--/06/07 08");
    }
    SUBCASE("an empty slot")
    {
        rig.drag(OrderSlot{2, 1}, OrderSlot{3, 1});
        CHECK(rig.order() == "00 03/01/02 05/04/--/07 08/--/06");
        CHECK(rig.box() == SeenBox{{{1, 3}, 1, 2}, Look::done});
        rig.undo();
        CHECK(rig.order() == asBefore);
    }
}

TEST_CASE("Escape puts the box back")
{
    BoxRig rig;
    rig.draw({2, 2}, {0, 1});
    rig.press(juce::ModifierKeys::leftButtonModifier, rig.middleOf(OrderSlot{1, 1}));
    rig.mouse.dragTo(rig.middleOf(OrderSlot{2, 1}));
    rig.type(juce::KeyPress{juce::KeyPress::escapeKey});
    CHECK(rig.box() == SeenBox{middleBox, Look::done});
    rig.letGo();
    CHECK(rig.order() == asBefore);
    CHECK(rig.boxesInView() == asBefore);
}

TEST_CASE("while a box moves, the column on screen and the music stay, also when that column moves as a whole")
{
    for (const bool isLooping : {false, true}) {
        CAPTURE(isLooping);
        BoxRig rig;
        rig.tap(1);
        rig.app.workspace.setLooping(isLooping);
        rig.app.workspace.togglePlay();
        rig.runSteps(3);
        REQUIRE(rig.app.workspace.playhead().place == 1);
        rig.draw({1, 1}, {0, 0});
        rig.press(juce::ModifierKeys::leftButtonModifier, rig.middleOf(OrderSlot{1, 0}));
        rig.mouse.dragTo(borderBefore(rig, {3, 0}));
        rig.letGo();
        REQUIRE(rig.order() == "--/--/02 05/--/06/07 00/01 03/04 08");
        rig.runSteps(2);
        CHECK(rig.app.workspace.playhead().place == 3); // 3 and 4 still play.
        CHECK(rig.selected() == "4");
        CHECK(rig.app.workspace.isLooping() == isLooping);
    }
}

TEST_CASE("a plain mouse drag from a selected empty slot brings the destination pattern back")
{
    BoxRig rig;
    rig.tap(OrderSlot{2, 1});
    rig.drag(OrderSlot{2, 1}, OrderSlot{0, 1});
    CHECK(rig.order() == "00/--/02 03/04 05/01/06/07 08");
    rig.undo();
    CHECK(rig.order() == asBefore);
}

TEST_CASE("disjoint Pattern Delete removes exactly the selected patterns in one edit")
{
    BoxRig rig;
    songs::Arranger arranger{rig.app};
    CellSelection cells{{0, 1, 1, 1}};
    cells.click({2, 2}, false, true);
    arranger.selectCells(cells);
    arranger.perform(songs::Action::remove);
    CHECK(rig.order() == "00/--/02 03/04 05/--/--/07 08");
    rig.undo();
    CHECK(rig.order() == asBefore);
}

TEST_CASE("disjoint Pattern drag by the first cluster keeps the gap and the second cluster")
{
    BoxRig rig;
    using Keys = juce::ModifierKeys;
    rig.press(Keys::leftButtonModifier, rig.middleOf(OrderSlot{0, 1}));
    rig.letGo();
    rig.press(Keys::leftButtonModifier | Keys::commandModifier, rig.middleOf(OrderSlot{2, 2}));
    rig.letGo();
    CHECK(rig.tooltip("Copy group").contains("selected patterns"));
    rig.press(Keys::leftButtonModifier, rig.middleOf(OrderSlot{0, 1}));
    rig.mouse.dragTo(rig.middleOf(OrderSlot{1, 1}));
    CHECK(rig.order() == asBefore);
    CHECK(rig.boxesInView() == "00/--/02 03/__ 05/--/--/07 08/--/06");
    rig.type(juce::KeyPress{juce::KeyPress::escapeKey});
    rig.letGo();
    CHECK(rig.order() == asBefore);
    rig.drag(OrderSlot{0, 1}, OrderSlot{1, 1});
    CHECK(rig.order() == "00/--/02 03/01 05/--/--/07 08/--/06");
    rig.press("Delete");
    CHECK(rig.order() == "00/--/02 03 05/--/--/07 08");
    rig.undo();
    rig.undo();
    CHECK(rig.order() == asBefore);
}

TEST_CASE("disjoint Pattern Copy keeps a silent column between the copied patterns")
{
    BoxRig rig;
    songs::Arranger arranger{rig.app};
    CellSelection cells{{0, 1, 1, 1}};
    cells.click({2, 2}, false, true);
    arranger.selectCells(cells);
    REQUIRE_FALSE(arranger.whyNot(songs::Action::copyGroup));
    arranger.perform(songs::Action::copyGroup);
    arranger.perform(songs::Action::pasteRepeats);
    CHECK(rig.order() == "00/01/02 --/01 09 --/--/06 03/04 05/--/06/07 08");
    rig.undo();
    CHECK(rig.order() == asBefore);
}
