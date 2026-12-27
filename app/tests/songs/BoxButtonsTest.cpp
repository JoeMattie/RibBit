// CLONE and REPEAT for all patterns in the box.

#include "BoxRig.h"

using namespace iconsequence;
using songs::PatternBlock;
using test::BoxRig;
using test::SeenBox;
using Look = songs::BlockFrame::Look;

namespace {
const std::string asBefore = "00/01/02 03/04 05/--/06/07 08";
}

TEST_CASE("CLONE and REPEAT put the box to its right, into new columns unless all slots there are empty")
{
    struct Case {
        const char* button;
        OrderSlot from, to; // Of the box
        const char* order;
        PatternBlock box;
    };
    for (const auto& [button, from, to, order, box] :
         {Case{"Repeat", {1, 1}, {0, 1}, "00/01/02 03/04 05/01/06/07 08/04", {{2, 3}, 1, 1}},
          Case{"Clone", {1, 1}, {0, 1}, "00/01/02 03/04 05/09/06/07 08/10", {{2, 3}, 1, 1}},
          Case{"Repeat", {1, 1}, {0, 0}, "00/01/02 03/04 00/01 03/04 05/--/06/07 08", {{2, 3}, 0, 1}},
          Case{"Clone", {1, 1}, {0, 0}, "00/01/02 03/04 09/10 11/12 05/--/06/07 08", {{2, 3}, 0, 1}},
          Case{"Repeat", {3, 0}, {2, 0}, "00/01/02 03/04 05/--/06/07 08 05 08", {{4, 5}, 0, 0}}}) {
        CAPTURE(order);
        BoxRig rig;
        rig.draw(from, to);
        const auto before = rig.box();
        REQUIRE_FALSE(rig.isGreyedOut(button));
        rig.press(button);
        CHECK(rig.order() == order);
        CHECK(rig.box() == SeenBox{box, Look::done});
        CHECK(rig.selected() == "1"); // The column on screen stays.
        rig.undo();
        CHECK(rig.order() == asBefore);
        CHECK(rig.box() == before);
        CHECK_FALSE(rig.app.editor.canUndo());
    }
}

TEST_CASE("CLONE and REPEAT take no pattern into the box that was not in it, also where one stands in the way of a gap")
{
    for (const auto& [button, copy, again] :
         {std::tuple{"Repeat", "--/04", "--/04"}, std::tuple{"Clone", "--/09", "--/10"}}) {
        CAPTURE(button);
        BoxRig rig;
        rig.draw({1, 1}, {1, 2}); // 04 and an empty slot. Beside that one stands 06.
        rig.press(button);
        const auto once = std::string{"00/01/02 03/04 "} + copy;
        CHECK(rig.order() == once + " 05/--/06/07 08");
        CHECK(rig.box() == SeenBox{{{2, 2}, 1, 2}, Look::done});
        rig.press(button);
        CHECK(rig.order() == once + " " + again + " 05/--/06/07 08");
        CHECK(rig.box() == SeenBox{{{3, 3}, 1, 2}, Look::done});
        rig.press("Delete");
        CHECK(rig.order() == once + " 05/--/06/07 08");
    }
}

TEST_CASE("pressed again, REPEAT goes on to the right, and the strip shows the last one")
{
    BoxRig rig;
    rig.draw({3, 0}, {2, 0});
    for (int i = 0; i < 20; ++i)
        rig.press("Repeat");
    const int last = static_cast<int>(rig.app.editor.song().order.size()) - 1;
    CHECK(last == 43);
    CHECK(rig.box() == SeenBox{{{last - 1, last}, 0, 0}, Look::done});
    CHECK(rig.strip.isInView(last));
    CHECK(rig.selected() == "1");
}

TEST_CASE("the box from the beginning is still there after as many steps as Undo can take back")
{
    BoxRig rig;
    rig.draw({1, 1}, {1, 0});
    const auto before = rig.box();
    const auto most = EditorOptions{}.mostUndoSteps;
    for (std::size_t i = 0; i < most; ++i)
        rig.press("Repeat");
    for (std::size_t i = 0; i < most; ++i)
        rig.undo();
    CHECK(rig.order() == asBefore);
    CHECK_FALSE(rig.app.editor.canUndo());
    CHECK(rig.box() == before);
}

TEST_CASE("CLONE and REPEAT of a box are greyed out when the song has no room, and say why")
{
    BoxRig rig{std::vector<test::ColumnNumbers>(mostOrderEntries - 1, {0})};
    rig.draw({1, 1}, {0, 0});
    for (const auto* button : {"Clone", "Repeat"}) {
        CAPTURE(button);
        CHECK(rig.isGreyedOut(button));
        CHECK(rig.tooltip(button).contains("500"));
    }
}
