// Two clicks on an empty slot of the song put a new pattern there.

#include "../Messages.h"
#include "SongRig.h"

using namespace iconsequence;
using test::ColumnNumbers;
using test::SongRig;
using Columns = std::vector<ColumnNumbers>;

namespace {
constexpr int none = -1;
const Columns three{{0, 1}, {4, 5}, {8, none, 9}};

struct ClickRig : SongRig {
    explicit ClickRig(const Columns& columns = three) : SongRig(columns) { app.workspace.addListener(&ear); }
    ~ClickRig() { app.workspace.removeListener(&ear); }

    template <typename Part>
    void click(Part part, int millisecondsLater = 1000)
    {
        mouse.press(middleOf(part), millisecondsLater);
        mouse.release();
        deliverChanges();
    }
    template <typename Part>
    void doubleClick(Part part)
    {
        click(part);
        click(part, 200);
    }
    bool isEmptyPattern(OrderSlot slot)
    {
        const Song& song = app.editor.song();
        const auto id = song.order.at(static_cast<std::size_t>(slot.place)).at(slot.row);
        return id && song.findPattern(*id)->slots == Pattern{}.slots;
    }

    struct Said final : Workspace::Listener {
        void messageToShow(const juce::String& text) override { last = text; }
        juce::String last;
    };
    Said ear;
};
} // namespace

TEST_CASE("two clicks on an empty slot put a new pattern there, also behind the last column")
{
    for (const auto& [slot, order] : {std::pair{OrderSlot{0, 2}, "00/01/02 04/05 08/--/09"},
                                      {{2, 1}, "00/01 04/05 08/02/09"},
                                      {{3, 0}, "00/01 04/05 08/--/09 02"},
                                      {{3, 3}, "00/01 04/05 08/--/09 --/--/--/02"},
                                      {{5, 1}, "00/01 04/05 08/--/09 --/02"}}) // All places there are the same one.
        for (const bool byFinger : {false, true}) {
            CAPTURE(order);
            CAPTURE(byFinger);
            ClickRig rig;
            rig.strip.isFinger = [=](const auto&) { return byFinger; };
            rig.click(slot);
            CHECK(rig.order() == "00/01 04/05 08/--/09");
            CHECK_FALSE(rig.app.editor.canUndo());
            rig.mouse.press(rig.middleOf(slot), 200);
            rig.deliverChanges();
            CHECK_FALSE(rig.app.editor.canUndo()); // It comes when the second one is let go.
            rig.mouse.release();
            rig.deliverChanges();
            CHECK(rig.order() == order);
            const OrderSlot landing{std::min(slot.place, 3), slot.row};
            CHECK(rig.selected() == std::to_string(landing.place + 1) + ":" + std::to_string(landing.row + 1));
            CHECK(rig.isEmptyPattern(landing));
            rig.undo();
            CHECK(rig.order() == "00/01 04/05 08/--/09");
            CHECK_FALSE(rig.app.editor.canUndo());
        }
}

TEST_CASE("one click, two slow ones, two on different slots, or a second one that is dragged make no pattern")
{
    ClickRig rig;
    const OrderSlot empty{1, 2};
    SUBCASE("one") { rig.click(empty); }
    SUBCASE("two slow ones")
    {
        rig.click(empty);
        rig.click(empty, 2000);
    }
    SUBCASE("different slots")
    {
        rig.click(empty);
        rig.click(OrderSlot{1, 3}, 200);
    }
    SUBCASE("dragged")
    {
        rig.click(empty);
        rig.mouse.press(rig.middleOf(empty), 200);
        rig.mouse.dragTo(rig.middleOf(empty).translated(9, 0));
        rig.mouse.release();
        rig.deliverChanges();
    }
    SUBCASE("let go elsewhere")
    {
        rig.click(empty);
        rig.mouse.press(rig.middleOf(empty), 200);
        rig.mouse.releaseAt(rig.middleOf(OrderSlot{1, 3}));
        rig.deliverChanges();
    }
    SUBCASE("the number of a column") { rig.doubleClick(1); }
    SUBCASE("behind the last number") { rig.doubleClick(4); }
    SUBCASE("a pattern") { rig.doubleClick(OrderSlot{1, 1}); }
    CHECK(rig.order() == "00/01 04/05 08/--/09");
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("a second click after the first one has scrolled the song is a first click again")
{
    ClickRig rig(Columns(40, {0}));
    int cutOff = 0;
    while (rig.strip.isInView(cutOff))
        ++cutOff;
    const OrderSlot empty{cutOff, 2};
    rig.mouse.press(rig.middleOf(empty).translated(-0.5f * songs::SlotBox::width + 2, 0));
    rig.mouse.release();
    rig.deliverChanges();
    REQUIRE(rig.strip.isInView(cutOff));
    rig.click(empty, 200); // The pointer has followed the slot, so this is no double click for JUCE.
    CHECK_FALSE(rig.app.editor.canUndo());
    rig.click(empty, 200);
    CHECK(rig.isEmptyPattern(empty));
}

TEST_CASE("a third click does nothing more")
{
    ClickRig rig;
    rig.doubleClick(OrderSlot{1, 2});
    rig.click(OrderSlot{1, 2}, 200);
    CHECK(rig.order() == "00/01 04/05/02 08/--/09");
    CHECK(rig.selected() == "2:3");
}

TEST_CASE("while GROUP asks for columns, two clicks on an empty slot only choose columns")
{
    ClickRig rig;
    rig.press("Group");
    SUBCASE("both the first and the last")
    {
        rig.doubleClick(OrderSlot{1, 2});
        CHECK(rig.app.workspace.group() == PlaceRange{1, 1});
    }
    SUBCASE("the last")
    {
        rig.click(OrderSlot{0, 0});
        rig.doubleClick(OrderSlot{1, 2});
        CHECK(rig.app.workspace.group() == PlaceRange{0, 1});
    }
    CHECK(rig.order() == "00/01 04/05 08/--/09");
    rig.doubleClick(OrderSlot{0, 3}); // After GROUP, it works again.
    CHECK(rig.order() == "00/01/--/02 04/05 08/--/09");
}

TEST_CASE("without a free number, two clicks change nothing, and the message says why")
{
    Columns columns{{0, 1, 2}, {3, 4, 5}};
    for (int number = 6; number + 3 < mostPatterns; number += 4)
        columns.push_back({number, number + 1, number + 2, number + 3});
    columns.push_back({mostPatterns - 2, mostPatterns - 1});
    ClickRig rig(columns);
    REQUIRE(rig.app.editor.song().patterns.size() == mostPatterns);
    rig.doubleClick(OrderSlot{0, 3});
    CHECK_FALSE(rig.app.editor.canUndo());
    CHECK(rig.ear.last == "A song can have 1000 patterns at most.");
}

TEST_CASE("the music goes on where it is when two clicks make a pattern")
{
    ClickRig rig;
    rig.app.workspace.togglePlay();
    rig.runSteps(3);
    rig.doubleClick(OrderSlot{2, 1});
    CHECK(rig.order() == "00/01 04/05 08/02/09");
    CHECK(rig.selected() == "3:2");
    rig.runSteps(1);
    CHECK(rig.app.workspace.playhead().place == 0);
}
