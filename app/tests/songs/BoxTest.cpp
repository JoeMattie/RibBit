// The box around several patterns: how the mouse draws it, what ends it, and DELETE.

#include "BoxRig.h"

using namespace iconsequence;
using songs::PatternBlock;
using test::BoxRig;
using test::SeenBox;
using Look = songs::BlockFrame::Look;

namespace {
constexpr int left = juce::ModifierKeys::leftButtonModifier, right = juce::ModifierKeys::rightButtonModifier;
constexpr int shiftLeft = left | juce::ModifierKeys::shiftModifier;
const std::string asBefore = "00/01/02 03/04 05/--/06/07 08";
constexpr PatternBlock middleBox{{0, 2}, 1, 2};

juce::Colour topEdge(BoxRig& rig, OrderSlot slot)
{
    const auto middle = rig.middleOf(slot).toInt();
    const auto image = rig.strip.createComponentSnapshot(rig.strip.getLocalBounds());
    return image.getPixelAt(middle.x, middle.y - songs::SlotBox::height / 2 + 1);
}

} // namespace

TEST_CASE("Shift and a left drag select patterns from filled and empty slots without editing the song")
{
    for (const OrderSlot start : {OrderSlot{2, 2}, OrderSlot{2, 1}}) {
        CAPTURE(start.row);
        BoxRig rig;
        rig.draw({1, 1}, {2, 2});
        rig.press(left | juce::ModifierKeys::shiftModifier, rig.middleOf(start));
        rig.mouse.dragTo(rig.middleOf(start).translated(-6, 0));
        rig.mouse.dragTo(rig.middleOf(OrderSlot{0, 0}));
        const PatternBlock wanted{{0, 2}, 0, start.row};
        CHECK(rig.box() == SeenBox{wanted, Look::drawn});
        CHECK(topEdge(rig, {0, 0}) == juce::Colours::white);
        rig.mouse.held = juce::ModifierKeys{left};
        rig.letGo();
        CHECK(rig.box() == SeenBox{wanted, Look::done});
        CHECK(topEdge(rig, {0, 0}) == look::colour::active);
        CHECK(rig.order() == asBefore);
        CHECK_FALSE(rig.app.editor.canUndo());
    }
}

TEST_CASE("a pen drag to the left from a pattern draws a box around all between, white at first and then green")
{
    BoxRig rig;
    rig.mouse.usePen();
    rig.press(right, rig.middleOf(OrderSlot{2, 2}));
    rig.mouse.dragTo(rig.middleOf(OrderSlot{2, 2}).translated(-6, 0));
    CHECK(rig.box() == SeenBox{{{2, 2}, 2, 2}, Look::drawn}); // It always holds the pattern where it began.
    rig.mouse.dragTo(rig.middleOf(OrderSlot{3, 0}));
    CHECK(rig.box() == SeenBox{{{2, 3}, 0, 2}, Look::drawn}); // Only the first way has to go to the left.
    rig.mouse.dragTo(rig.middleOf(OrderSlot{0, 1}));
    CHECK(rig.box() == SeenBox{middleBox, Look::drawn});
    CHECK(rig.boxesInView() == asBefore);
    rig.letGo();
    CHECK(rig.box() == SeenBox{middleBox, Look::done});
    CHECK(rig.deleteSays() == "DELETE BOX");
    CHECK(rig.order() == asBefore);
    CHECK(rig.selected() == "1");
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("from an empty slot, Shift-left and the pen draw a box in any direction, also from behind the song")
{
    for (const int button : {shiftLeft, right}) {
        CAPTURE(button);
        for (const auto& [from, to, wanted] :
             {std::tuple{OrderSlot{2, 1}, OrderSlot{3, 0}, PatternBlock{{2, 3}, 0, 1}},
              {OrderSlot{2, 1}, OrderSlot{2, 3}, PatternBlock{{2, 2}, 1, 3}},
              {OrderSlot{0, 3}, OrderSlot{1, 0}, PatternBlock{{0, 1}, 0, 3}},
              {OrderSlot{6, 3}, OrderSlot{2, 2}, PatternBlock{{2, 3}, 2, 3}}}) {
            CAPTURE(from.place);
            CAPTURE(to.place);
            BoxRig rig;
            if (button == right)
                rig.mouse.usePen();
            rig.press(button, rig.middleOf(from));
            rig.mouse.dragTo(rig.middleOf(to));
            CHECK(rig.box() == SeenBox{wanted, Look::drawn});
            rig.letGo();
            CHECK(rig.box() == SeenBox{wanted, Look::done});
            CHECK(rig.order() == asBefore);
        }
    }
}

TEST_CASE("a small slip on an empty slot draws no box, and neither does a finger or a drag over empty slots only")
{
    BoxRig rig;
    SUBCASE("a slip")
    {
        rig.press(left, rig.middleOf(OrderSlot{2, 1}));
        rig.mouse.dragTo(rig.middleOf(OrderSlot{2, 1}).translated(9, 0));
        CHECK_FALSE(rig.box());
        rig.letGo();
        CHECK(rig.selected() == "3:2"); // It was a click.
    }
    SUBCASE("a finger")
    {
        rig.strip.isFinger = [](const auto&) { return true; };
        rig.press(left, rig.middleOf(OrderSlot{2, 1}));
        rig.mouse.dragTo(rig.middleOf(OrderSlot{0, 0}));
        CHECK_FALSE(rig.box());
        rig.letGo();
    }
    SUBCASE("nothing in it")
    {
        rig.draw({3, 1}, {3, 3});
        CHECK(rig.deleteSays() == "DELETE");
    }
    CHECK_FALSE(rig.box());
    CHECK(rig.order() == asBefore);
}

TEST_CASE("a box is drawn too when the release is the first that tells of a way")
{
    for (const auto& [button, from] : {std::pair{shiftLeft, OrderSlot{2, 1}}, {right, {2, 1}}, {right, {2, 0}}}) {
        CAPTURE(button);
        BoxRig rig;
        if (button == right)
            rig.mouse.usePen();
        rig.press(button, rig.middleOf(from));
        rig.mouse.releaseAt(rig.middleOf(OrderSlot{0, 0}));
        rig.deliverChanges();
        CHECK(rig.box() == SeenBox{{{0, 2}, 0, from.row}, Look::done});
        CHECK(rig.order() == asBefore);
    }
}

TEST_CASE("DELETE takes out all patterns in the box in one step, and Undo brings them back with the box")
{
    struct Case {
        OrderSlot from, to;
        const char* order;
    };
    for (const auto& [from, to, order] :
         {Case{{2, 2}, {0, 1}, "00 03 05/--/--/07 08"}, Case{{1, 1}, {0, 0}, "--/--/02 05/--/06/07 08"},
          Case{{3, 0}, {2, 0}, "00/01/02 03/04 --/--/06/07"}, Case{{3, 0}, {1, 0}, "00/01/02 --/04 --/--/06/07"},
          Case{{0, 1}, {0, 1}, "00/--/02 03/04 05/--/06/07 08"}}) {
        CAPTURE(order);
        BoxRig rig;
        rig.draw(from, to);
        const auto box = rig.box();
        REQUIRE(box);
        rig.press("Delete");
        CHECK(rig.order() == order);
        CHECK(rig.app.editor.song().patterns.size() == 9); // They keep their notes.
        CHECK_FALSE(rig.box());
        CHECK(rig.deleteSays() == "DELETE");
        rig.undo();
        CHECK(rig.order() == asBefore);
        CHECK(rig.box() == box);
        CHECK_FALSE(rig.app.editor.canUndo());
    }
}

TEST_CASE("after DELETE of a box, the same column is on screen, or the one that has moved up")
{
    for (const auto& [shown, after] : {std::pair{0, 0}, {1, 1}, {2, 1}, {3, 1}}) {
        CAPTURE(shown);
        BoxRig rig;
        rig.tap(shown);
        rig.draw({2, 1}, {1, 0}); // Column 2 goes, and column 3 stays with two patterns.
        rig.press("Delete");
        REQUIRE(rig.order() == "00/01/02 --/--/06/07 08");
        CHECK(rig.shown() == (shown == 3 ? 2 : after));
    }
}

TEST_CASE("a box around all patterns cannot be deleted, because the song would have none")
{
    BoxRig rig;
    rig.draw({4, 0}, {0, 3});
    REQUIRE(rig.box() == SeenBox{{{0, 3}, 0, 3}, Look::done});
    CHECK(rig.isGreyedOut("Delete"));
}

TEST_CASE("while there is a box, the buttons for one pattern are greyed out and say why")
{
    BoxRig rig;
    rig.tap(OrderSlot{1, 1});
    rig.draw({2, 2}, {0, 1});
    for (const auto* title : {"New", "Lower pattern number", "Higher pattern number"}) {
        CAPTURE(title);
        CHECK(rig.isGreyedOut(title));
        CHECK(rig.tooltip(title).contains("There is a box around patterns. Tap a pattern to end it."));
    }
    rig.tap(OrderSlot{1, 1});
    for (const auto* title : {"New", "Lower pattern number", "Higher pattern number"})
        CHECK_FALSE(rig.isGreyedOut(title));
}

TEST_CASE("a right click inside the box clears only the clicked pattern")
{
    BoxRig rig;
    rig.draw({2, 2}, {0, 1});
    const auto before = rig.box();
    REQUIRE(before);
    rig.press(right, rig.middleOf(OrderSlot{1, 1}));
    rig.letGo();
    CHECK(rig.order() == "00/01/02 03 05/--/06/07 08");
    CHECK(rig.box() == before);
    rig.undo();
    CHECK(rig.order() == asBefore);
    CHECK(rig.box() == before);
}

TEST_CASE("a tap, a group and any change of the song end the box")
{
    BoxRig rig;
    rig.draw({2, 2}, {0, 1});
    REQUIRE(rig.box());
    SUBCASE("a pattern") { rig.tap(OrderSlot{1, 1}); }
    SUBCASE("an empty slot") { rig.tap(OrderSlot{2, 1}); }
    SUBCASE("a number") { rig.tap(1); }
    SUBCASE("behind the last column") { rig.tap(OrderSlot{5, 1}); }
    SUBCASE("a right click on a number")
    {
        rig.press(right, rig.middleOf(1));
        rig.letGo();
        CHECK(rig.order() == asBefore);
        CHECK(rig.selected() == "1");
    }
    SUBCASE("a new box around nothing, behind the last column") { rig.draw({4, 0}, {4, 2}, shiftLeft); }
    SUBCASE("GROUP") { rig.press("Group"); }
    SUBCASE("a group by its numbers")
    {
        rig.press(right, rig.middleOf(2));
        rig.mouse.dragTo(rig.middleOf(1));
        rig.letGo();
        CHECK(rig.app.workspace.group() == PlaceRange{1, 2});
        CHECK(rig.deleteSays() == "DELETE 2-3");
    }
    SUBCASE("a drag of a column")
    {
        rig.press(left, rig.middleOf(3));
        rig.mouse.dragTo(rig.middleOf(0));
        rig.letGo();
        CHECK(rig.order() == "08 00/01/02 03/04 05/--/06/07");
    }
    CHECK_FALSE(rig.box());
}

TEST_CASE("a right click on a number leaves the group as it is")
{
    BoxRig rig;
    rig.selectGroup(1, 2);
    rig.press(right, rig.middleOf(0));
    rig.letGo();
    CHECK(rig.app.workspace.group() == PlaceRange{1, 2});
    CHECK(rig.deleteSays() == "DELETE 2-3");
}

TEST_CASE("Escape ends a box that is being drawn, and the one from before stays")
{
    BoxRig rig;
    rig.draw({2, 2}, {0, 1});
    rig.mouse.usePen();
    rig.press(right, rig.middleOf(OrderSlot{1, 0}));
    rig.mouse.dragTo(rig.middleOf(OrderSlot{0, 0}));
    CHECK(rig.box() == SeenBox{{{0, 1}, 0, 0}, Look::drawn});
    rig.type(juce::KeyPress{juce::KeyPress::escapeKey});
    CHECK(rig.box() == SeenBox{middleBox, Look::done});
    rig.letGo();
    CHECK(rig.box() == SeenBox{middleBox, Look::done});
}

TEST_CASE("a box ends the group, and the column on screen, the music and Loop stay as they are")
{
    BoxRig rig;
    rig.selectGroup(1, 2);
    rig.tap(2);
    rig.app.workspace.setLooping(true);
    rig.app.workspace.togglePlay();
    rig.runSteps(3);
    REQUIRE(rig.app.workspace.playhead().place == 2);
    rig.draw({1, 1}, {0, 0});
    CHECK(rig.box() == SeenBox{{{0, 1}, 0, 1}, Look::done});
    CHECK_FALSE(rig.app.workspace.group());
    CHECK(rig.app.workspace.isLooping());
    CHECK(rig.selected() == "3");
    rig.runSteps(stepCount);
    CHECK(rig.app.workspace.playhead().place == 2);
    CHECK(rig.box());
}

TEST_CASE("a sideways second press sweeps the original pattern box from the grabbed cell")
{
    for (const bool cancel : {false, true}) {
        BoxRig rig({{0, 1, 2}, {3, 4}, {5, 6}, {7, 8, 9}, {0, 1}});
        rig.draw({2, 0}, {3, 1}, left | juce::ModifierKeys::shiftModifier);
        const auto before = rig.app.editor.song();
        const OrderSlot start{3, 1};
        rig.tap(start);
        rig.mouse.press(rig.middleOf(start), 100);
        rig.mouse.dragTo(rig.middleOf(OrderSlot{1, 1}));
        CHECK(rig.app.editor.song() == before);
        CHECK(rig.boxesInView() == "--/--/02 -- -- --/--/09 00/01");
        if (cancel)
            rig.type(juce::KeyPress{juce::KeyPress::escapeKey});
        rig.letGo();
        if (!cancel) {
            CHECK(rig.order() == "--/--/02 --/--/09 00/01");
            CHECK(rig.app.editor.song().patterns == before.patterns);
            rig.app.workspace.undo();
        }
        CHECK(rig.app.editor.song() == before);
    }
}

TEST_CASE("a sideways second press cannot sweep away the last pattern in the song")
{
    BoxRig rig({{0, 1}, {2, 3}, {4}});
    rig.draw({0, 0}, {1, 1}, left | juce::ModifierKeys::shiftModifier);
    const OrderSlot start{0, 0};
    rig.tap(start);
    rig.mouse.press(rig.middleOf(start), 100);
    rig.mouse.dragTo(rig.middleOf(OrderSlot{2, 0}));
    CHECK(rig.boxesInView() == rig.order());
    rig.letGo();
    CHECK(rig.order() == "00/01 02/03 04");
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("plain drag outside the pattern selection draws a box without changing the order")
{
    const OrderSlot from{2, 1};
    for (const OrderSlot to : {OrderSlot{0, 2}, OrderSlot{3, 0}}) {
        BoxRig rig;
        rig.draw({0, 0}, {1, 1});
        const auto box = songs::blockBetween(from, to);
        rig.press(left, rig.middleOf(from));
        rig.mouse.dragTo(rig.middleOf(from).translated(6, 0));
        rig.mouse.dragTo(rig.middleOf(to));
        CHECK(rig.box() == SeenBox{box, Look::drawn});
        CHECK(rig.boxesInView() == asBefore);
        rig.letGo();
        CHECK(rig.box() == SeenBox{box, Look::done});
        CHECK(rig.order() == asBefore);
        CHECK_FALSE(rig.app.editor.canUndo());
    }
}

TEST_CASE("the pattern eraser follows one empty cell at a time")
{
    BoxRig rig;
    rig.press(right, rig.middleOf(OrderSlot{0, 3}));
    rig.mouse.dragTo(rig.middleOf(OrderSlot{1, 3}));
    CHECK(topEdge(rig, {1, 3}) == look::colour::ribbitRed);
    rig.mouse.dragTo(rig.middleOf(OrderSlot{3, 3}));
    CHECK(topEdge(rig, {3, 3}) == look::colour::ribbitRed);
    CHECK(topEdge(rig, {1, 3}) != look::colour::ribbitRed);
    rig.letGo();
    CHECK(topEdge(rig, {3, 3}) != look::colour::ribbitRed);
}

TEST_CASE("a right drag outside a pattern box erases from the press with the box size")
{
    for (const bool gap : {false, true})
        for (const bool cancel : {false, true}) {
            CAPTURE(gap);
            CAPTURE(cancel);
            BoxRig rig({{0}, {1, 2, 3}, {4, 5, 6}, {7, 8, 9}, {gap ? -1 : 1, 2, 3}, {4, 5, 6, 7}, {8, 9, 0, 1}, {2}});
            rig.draw({1, 0}, {2, 1}, shiftLeft);
            const auto before = rig.app.editor.song();
            rig.press(right, rig.middleOf(OrderSlot{4, 0}));
            rig.mouse.dragTo(rig.middleOf(OrderSlot{4, 0}).translated(3, 0));
            CHECK(rig.boxesInView() == rig.order());
            rig.mouse.dragTo(rig.middleOf(OrderSlot{4, 0}).translated(6, 0));
            CHECK(rig.boxesInView() == "00 01/02/03 04/05/06 07/08/09 --/--/03 --/--/06/07 08/09/00/01 02");
            rig.mouse.dragTo(rig.middleOf(OrderSlot{5, 0}));
            CHECK(topEdge(rig, {5, 0}) == look::colour::ribbitRed);
            CHECK(topEdge(rig, {6, 0}) == look::colour::ribbitRed);
            CHECK(topEdge(rig, {4, 0}) != look::colour::ribbitRed);
            CHECK(rig.boxesInView() == "00 01/02/03 04/05/06 07/08/09 --/--/03 --/--/06/07 --/--/00/01 02");
            rig.mouse.dragTo(rig.middleOf(OrderSlot{2, 0}));
            const std::string expected = "00 01/02/03 --/--/06 --/--/09 --/--/03 --/--/06/07 --/--/00/01 02";
            CHECK(rig.boxesInView() == expected);
            CHECK(rig.app.editor.song() == before);
            if (cancel)
                rig.type(juce::KeyPress{juce::KeyPress::escapeKey});
            rig.letGo();
            if (!cancel) {
                CHECK(rig.order() == expected);
                rig.undo();
            }
            CHECK(rig.app.editor.song() == before);
            CHECK_FALSE(rig.app.editor.canUndo());
        }
}

TEST_CASE("a right drag inside a pattern box repeats linked rows at whole widths, including gaps")
{
    for (int grab = 0; grab < 4; ++grab) {
        CAPTURE(grab);
        BoxRig rig({{0, 1}, {-1, 2}, {3}, {4, 5}});
        rig.draw({0, 0}, {3, 1}, shiftLeft);
        const auto before = rig.order();
        rig.press(right, rig.middleOf(OrderSlot{grab, 0}));
        rig.mouse.dragTo(rig.middleOf(OrderSlot{3, 1}));
        CHECK(rig.boxesInView() == before);
        auto expected = before;
        for (int start : {4, 8, 12}) {
            expected += " " + before;
            if (grab == 2 && start < 12)
                continue;
            rig.mouse.dragTo(rig.middleOf(OrderSlot{start, 2}));
            CHECK(topEdge(rig, {4, 0}) == look::colour::ribbitRed);
            CHECK(topEdge(rig, {start + 3, 0}) == look::colour::ribbitRed);
            CHECK(topEdge(rig, {start + 4, 0}) != look::colour::ribbitRed);
            CHECK(rig.boxesInView() == expected);
            rig.mouse.dragTo(rig.middleOf(OrderSlot{start + 3, 0}));
            CHECK(rig.boxesInView() == expected);
        }
        rig.mouse.dragTo(rig.middleOf(OrderSlot{grab, 0}));
        CHECK(rig.boxesInView() == expected);
        CHECK(rig.order() == before);
        if (grab == 0)
            rig.type(juce::KeyPress{juce::KeyPress::escapeKey});
        rig.letGo();
        if (grab != 0) {
            CHECK(rig.order() == expected);
            const auto& order = rig.app.editor.song().order;
            REQUIRE(order.size() == 16);
            for (std::size_t place = 4; place < order.size(); ++place) {
                CHECK(order[place].patterns == order[place % 4].patterns);
                CHECK(order[place].identity != order[place - 4].identity);
            }
            rig.undo();
        }
        CHECK(rig.order() == before);
        CHECK_FALSE(rig.app.editor.canUndo());
    }
}

TEST_CASE("an appended pattern box keeps a whole column of silence between linked patterns")
{
    BoxRig rig({{0}, {-1, 1}, {2}});
    const auto before = rig.app.editor.song();
    rig.draw({0, 0}, {2, 0}, shiftLeft);
    rig.press(right, rig.middleOf(OrderSlot{1, 0}));
    rig.mouse.dragTo(rig.middleOf(OrderSlot{3, 0}));
    CHECK(rig.boxesInView() == "00 --/01 02 00 --/03 02");
    CHECK(rig.app.editor.song() == before);
    rig.letGo();
    CHECK(rig.order() == "00 --/01 02 00 --/03 02");
    const auto* silence = rig.app.editor.song().findPattern(test::numbered(3));
    CHECK((silence && isEmpty(*silence)));

    rig.app.workspace.setLooping(false);
    rig.app.workspace.togglePlay();
    rig.runSteps(4 * stepCount + 1);
    CHECK(rig.app.workspace.playhead().place == 4);
    rig.runSteps(stepCount);
    CHECK(rig.app.workspace.playhead().place == 5);
    rig.app.workspace.togglePlay();
    rig.undo();
    CHECK(rig.app.editor.song() == before);
    CHECK_FALSE(rig.app.editor.canUndo());
}

namespace {
struct PatternSpot {
    OrderSlot slot;
    float across = 0.5f, down = 0.5f;
};

juce::Point<float> pointAt(BoxRig& rig, PatternSpot spot)
{
    auto* box = rig.columnInView(spot.slot.place);
    REQUIRE(box != nullptr);
    const auto& tile = box->slots.at(static_cast<std::size_t>(spot.slot.row));
    const auto local = tile.getLocalBounds().toFloat().getRelativePoint(spot.across, spot.down);
    return rig.strip.getLocalPoint(&tile, local);
}
} // namespace

TEST_CASE("Pattern Grid marquee selection uses the 50% midpoint rule in all directions for Shift-drag and Select-mode left-drag")
{
    struct Case {
        const char* name;
        PatternSpot from, to;
        PatternBlock expected;
    };
    const std::vector<Case> cases{
        {"right, past 50% excludes start", {{0, 1}, 0.8f, 0.5f}, {{3, 1}, 0.8f, 0.5f}, {{1, 3}, 1, 1}},
        {"right, far to far", {{0, 1}, 0.2f, 0.5f}, {{3, 1}, 0.8f, 0.5f}, {{0, 3}, 1, 1}},
        {"right, far to near excludes end", {{0, 1}, 0.2f, 0.5f}, {{3, 1}, 0.2f, 0.5f}, {{0, 2}, 1, 1}},
        {"right, near to near excludes both ends", {{0, 1}, 0.8f, 0.5f}, {{3, 1}, 0.2f, 0.5f}, {{1, 2}, 1, 1}},
        {"left, past 50% excludes start", {{3, 1}, 0.2f, 0.5f}, {{0, 1}, 0.2f, 0.5f}, {{0, 2}, 1, 1}},
        {"left, near to near excludes both ends", {{3, 1}, 0.2f, 0.5f}, {{0, 1}, 0.8f, 0.5f}, {{1, 2}, 1, 1}},
        {"down, past 50% excludes start", {{1, 0}, 0.5f, 0.8f}, {{1, 3}, 0.5f, 0.8f}, {{1, 1}, 1, 3}},
        {"down, near to near excludes both ends", {{1, 0}, 0.5f, 0.8f}, {{1, 3}, 0.5f, 0.2f}, {{1, 1}, 1, 2}},
        {"up, past 50% excludes start", {{1, 3}, 0.5f, 0.2f}, {{1, 0}, 0.5f, 0.2f}, {{1, 1}, 0, 2}},
        {"up, near to near excludes both ends", {{1, 3}, 0.5f, 0.2f}, {{1, 0}, 0.5f, 0.8f}, {{1, 1}, 1, 2}},
        {"down-right diagonal, past 50% on both axes", {{0, 0}, 0.8f, 0.8f}, {{2, 2}, 0.8f, 0.8f}, {{1, 2}, 1, 2}},
        {"up-left diagonal, past 50% on both axes", {{3, 3}, 0.2f, 0.2f}, {{1, 1}, 0.2f, 0.2f}, {{1, 2}, 1, 2}},
        {"down-left diagonal, past 50% vertically only", {{3, 0}, 0.8f, 0.8f}, {{1, 2}, 0.2f, 0.8f}, {{1, 3}, 1, 2}},
        {"up-right diagonal, past 50% horizontally only", {{0, 3}, 0.8f, 0.8f}, {{2, 1}, 0.8f, 0.2f}, {{1, 2}, 1, 3}},
        {"flat horizontal drag uses pointer row", {{0, 1}, 0.8f, 0.2f}, {{2, 1}, 0.8f, 0.3f}, {{1, 2}, 1, 1}},
        {"flat vertical drag uses pointer column", {{1, 0}, 0.2f, 0.8f}, {{1, 2}, 0.3f, 0.8f}, {{1, 1}, 1, 2}},
        {"short drag crossing no midpoint selects pointer cell", {{0, 1}, 0.8f, 0.5f}, {{1, 1}, 0.2f, 0.5f}, {{1, 1}, 1, 1}},
    };

    const std::vector<test::ColumnNumbers> fullGrid{
        {0, 1, 2, 3}, {4, 5, 6, 7}, {8, 9, 10, 11}, {12, 13, 14, 15}};
    for (const bool selectMode : {false, true}) {
        CAPTURE(selectMode);
        for (const auto& [name, from, to, expected] : cases) {
            CAPTURE(name);
            BoxRig rig(fullGrid);
            const auto before = rig.order();
            if (selectMode) {
                rig.area.pressSelect();
                rig.deliverChanges();
                REQUIRE(rig.app.workspace.openPatternSelection());
            }
            rig.press(selectMode ? left : shiftLeft, pointAt(rig, from));
            rig.mouse.dragTo(pointAt(rig, to));
            CHECK(rig.box() == SeenBox{expected, Look::drawn});
            rig.letGo();
            CHECK(rig.box() == SeenBox{expected, Look::done});
            CHECK_FALSE(rig.app.workspace.openPatternSelection());
            CHECK(rig.order() == before);
            CHECK_FALSE(rig.app.editor.canUndo());
        }
    }
}

TEST_CASE("Pattern Grid marquee preview updates as the pointer crosses the 50% midpoint inside a cell")
{
    BoxRig rig({{0, 1, 2, 3}, {4, 5, 6, 7}, {8, 9, 10, 11}, {12, 13, 14, 15}});
    for (const bool selectMode : {false, true}) {
        CAPTURE(selectMode);
        if (selectMode) {
            rig.area.pressSelect();
            rig.deliverChanges();
        }
        rig.press(selectMode ? left : shiftLeft, pointAt(rig, {{0, 1}, 0.8f, 0.5f}));
        rig.mouse.dragTo(pointAt(rig, {{2, 1}, 0.4f, 0.5f}));
        CHECK(rig.box() == SeenBox{{{1, 1}, 1, 1}, Look::drawn});
        rig.mouse.dragTo(pointAt(rig, {{2, 1}, 0.6f, 0.5f}));
        CHECK(rig.box() == SeenBox{{{1, 2}, 1, 1}, Look::drawn});
        rig.mouse.dragTo(pointAt(rig, {{2, 1}, 0.45f, 0.5f}));
        CHECK(rig.box() == SeenBox{{{1, 1}, 1, 1}, Look::drawn});
        rig.mouse.releaseAt(pointAt(rig, {{2, 1}, 0.55f, 0.5f}));
        rig.mouse.held = juce::ModifierKeys{left};
        rig.deliverChanges();
        CHECK(rig.box() == SeenBox{{{1, 2}, 1, 1}, Look::done});
    }
}

TEST_CASE("Pattern Grid empty-space left-drag applies the 50% midpoint rule in all directions")
{
    struct Case {
        const char* name;
        PatternSpot from, to;
        PatternBlock expected;
    };
    const std::vector<Case> cases{
        {"right from empty slot past 50%", {{1, 1}, 0.8f, 0.5f}, {{3, 1}, 0.8f, 0.5f}, {{2, 3}, 1, 1}},
        {"left from empty slot past 50%", {{1, 1}, 0.2f, 0.5f}, {{0, 1}, 0.2f, 0.5f}, {{0, 0}, 1, 1}},
        {"down from empty slot past 50%", {{1, 1}, 0.5f, 0.8f}, {{1, 3}, 0.5f, 0.8f}, {{1, 1}, 2, 3}},
        {"up from empty slot past 50%", {{1, 1}, 0.5f, 0.2f}, {{1, 0}, 0.5f, 0.2f}, {{1, 1}, 0, 0}},
    };
    const std::vector<test::ColumnNumbers> withGap{
        {0, 1, 2, 3}, {4, -1, 5, 6}, {7, 8, 9, 10}, {11, 12, 13, 14}};
    for (const auto& [name, from, to, expected] : cases) {
        CAPTURE(name);
        BoxRig rig(withGap);
        const auto before = rig.order();
        rig.press(left, pointAt(rig, from));
        rig.mouse.dragTo(pointAt(rig, to));
        CHECK(rig.box() == SeenBox{expected, Look::drawn});
        rig.letGo();
        CHECK(rig.box() == SeenBox{expected, Look::done});
        CHECK(rig.order() == before);
        CHECK_FALSE(rig.app.editor.canUndo());
    }

    // Starting past 50% of the last column and dragging right into empty space beyond the song selects nothing.
    BoxRig rig(withGap);
    rig.press(shiftLeft, pointAt(rig, {{3, 1}, 0.8f, 0.5f}));
    rig.mouse.dragTo(pointAt(rig, {{4, 1}, 0.8f, 0.5f}));
    CHECK_FALSE(rig.box());
    rig.letGo();
    CHECK_FALSE(rig.box());
}

TEST_CASE("Pattern Grid single-click selection and non-marquee gestures stay unchanged near cell edges")
{
    SUBCASE("single-click near edges and wobble inside one cell")
    {
        for (const auto& spot :
             {PatternSpot{{1, 1}, 0.15f, 0.15f}, PatternSpot{{1, 1}, 0.85f, 0.15f}, PatternSpot{{1, 1}, 0.15f, 0.85f},
              PatternSpot{{1, 1}, 0.85f, 0.85f}}) {
            BoxRig rig;
            rig.press(left, pointAt(rig, spot));
            rig.mouse.dragTo(pointAt(rig, spot).translated(2.0f, 1.0f));
            CHECK_FALSE(rig.box());
            rig.letGo();
            CHECK_FALSE(rig.box());
            CHECK(rig.selected() == "2:2");
            CHECK(rig.order() == asBefore);
        }
        for (const bool selectMode : {false, true})
            for (const auto& spot : {PatternSpot{{1, 1}, 0.15f, 0.15f}, PatternSpot{{1, 1}, 0.85f, 0.85f}}) {
                BoxRig rig;
                if (selectMode) {
                    rig.area.pressSelect();
                    rig.deliverChanges();
                }
                rig.press(selectMode ? left : shiftLeft, pointAt(rig, spot));
                rig.mouse.dragTo(pointAt(rig, {{1, 1}, 1.0f - spot.across, 1.0f - spot.down}));
                if (selectMode)
                    CHECK(rig.box() == SeenBox{{{0, 0}, 0, 0}, Look::drawn});
                else
                    CHECK_FALSE(rig.box());
                rig.letGo();
                CHECK_FALSE(rig.app.workspace.openPatternSelection());
                if (selectMode) {
                    CHECK_FALSE(rig.box());
                    CHECK(rig.selected() == "2:2");
                } else {
                    CHECK(rig.box() == SeenBox{{{0, 1}, 0, 1}, Look::done});
                    CHECK(rig.selected() == "1");
                }
                CHECK(rig.order() == asBefore);
            }
    }
    SUBCASE("plain left-drag swap starting past 50% still swaps occupied patterns")
    {
        BoxRig rig;
        rig.press(left, pointAt(rig, {{0, 0}, 0.85f, 0.5f}));
        rig.mouse.dragTo(pointAt(rig, {{1, 0}, 0.5f, 0.5f}));
        rig.letGo();
        CHECK(rig.order() == "03/01/02 00/04 05/--/06/07 08");
        CHECK_FALSE(rig.box());
    }
    SUBCASE("right-drag repeat and erase starting past 50% still edit the song")
    {
        BoxRig rig({{0, 1}, {2, 3}, {4, 5}, {6, 7}});
        rig.draw({0, 0}, {1, 1}, shiftLeft);
        rig.press(right, pointAt(rig, {{0, 0}, 0.85f, 0.5f}));
        rig.mouse.dragTo(pointAt(rig, {{2, 0}, 0.5f, 0.5f}));
        rig.letGo();
        CHECK(rig.order() == "00/01 02/03 00/01 02/03");

        rig.press(right, pointAt(rig, {{2, 0}, 0.85f, 0.5f}));
        rig.mouse.dragTo(pointAt(rig, {{2, 0}, 0.85f, 0.5f}).translated(6, 0));
        rig.letGo();
        CHECK(rig.order() == "00/01 02/03");
    }
}

TEST_CASE("Shift clicks keep the original anchor across pattern boxes")
{
    BoxRig rig;
    rig.press(left, rig.middleOf(OrderSlot{1, 1}));
    rig.letGo();
    for (const OrderSlot end : {OrderSlot{0, 0}, OrderSlot{3, 2}}) {
        rig.press(shiftLeft, rig.middleOf(end));
        rig.letGo();
        CHECK(rig.box() == SeenBox{songs::blockBetween({1, 1}, end), Look::done});
    }
    CHECK(rig.order() == asBefore);
}

TEST_CASE("Shift at press keeps drawing a pattern box after a slip and key release")
{
    BoxRig rig;
    const auto start = rig.middleOf(OrderSlot{0, 0});
    rig.press(shiftLeft, start);
    rig.mouse.dragTo(start.translated(6, 0));
    rig.mouse.held = juce::ModifierKeys{left};
    rig.mouse.dragTo(rig.middleOf(OrderSlot{2, 1}));
    rig.letGo();
    CHECK(rig.box() == SeenBox{{{0, 2}, 0, 1}, Look::done});
    CHECK(rig.order() == asBefore);
}

TEST_CASE("adding pattern boxes outlines only the outside edges and preserves gaps")
{
    BoxRig rig;
    constexpr int add = left | juce::ModifierKeys::commandModifier;
    const auto click = [&](int keys, OrderSlot slot) {
        rig.press(keys, rig.middleOf(slot));
        rig.letGo();
    };
    click(left, {0, 0});
    click(add, {2, 2});
    click(add | juce::ModifierKeys::shiftModifier, {3, 3});
    CHECK(topEdge(rig, {0, 0}) == look::colour::active);
    CHECK(topEdge(rig, {2, 2}) == look::colour::active);
    CHECK(topEdge(rig, {3, 2}) == look::colour::active);
    CHECK(topEdge(rig, {3, 3}) != look::colour::active);
    CHECK(topEdge(rig, {1, 1}) != look::colour::active);
    click(add, {3, 2});
    CHECK(topEdge(rig, {3, 2}) != look::colour::active);
    CHECK(topEdge(rig, {3, 3}) == look::colour::active);
    click(shiftLeft, {2, 1});
    CHECK(rig.box() == SeenBox{{{2, 3}, 1, 2}, Look::done});
    rig.press(add | juce::ModifierKeys::shiftModifier, rig.middleOf(OrderSlot{0, 0}));
    rig.mouse.dragTo(rig.middleOf(OrderSlot{0, 2}));
    CHECK(topEdge(rig, {0, 0}) == juce::Colours::white);
    CHECK(topEdge(rig, {2, 1}) == look::colour::active);
    rig.letGo();
    CHECK(topEdge(rig, {0, 0}) == look::colour::active);
    CHECK(topEdge(rig, {2, 1}) == look::colour::active);
    CHECK(topEdge(rig, {1, 1}) != look::colour::active);
    rig.draw({1, 0}, {2, 2}, shiftLeft);
    CHECK(rig.box() == SeenBox{{{1, 2}, 0, 2}, Look::done});
    CHECK(rig.order() == asBefore);
    CHECK_FALSE(rig.app.editor.canUndo());
}
