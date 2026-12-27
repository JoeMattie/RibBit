// The box around several patterns: how the mouse draws it, what ends it, and DELETE.

#include "SongRig.h"

using namespace iconsequence;
using songs::PatternBlock;
using test::ColumnNumbers;
using test::SongRig;
using Columns = std::vector<ColumnNumbers>;
using Mods = juce::ModifierKeys;

namespace {
constexpr int left = Mods::leftButtonModifier, right = Mods::rightButtonModifier;
constexpr int none = -1;
const Columns four{{0, 1, 2}, {3, 4}, {5, none, 6, 7}, {8}};
const std::string asBefore = "00/01/02 03/04 05/--/06/07 08";

struct Seen {
    PatternBlock block;
    bool isGreen;
    friend bool operator==(const Seen&, const Seen&) = default;
};

struct BoxRig : SongRig {
    explicit BoxRig(const Columns& columns = four) : SongRig(columns) {}

    using SongRig::press;
    void press(int button, juce::Point<float> point)
    {
        mouse.held = Mods{button};
        mouse.press(point);
    }
    void letGo()
    {
        mouse.release();
        mouse.held = Mods{left};
        deliverChanges();
    }
    // To the left first, which counts on a pattern.
    void draw(OrderSlot from, OrderSlot to, int button = right)
    {
        press(button, middleOf(from));
        mouse.dragTo(middleOf(from).translated(-6, 0));
        mouse.dragTo(middleOf(to));
        letGo();
    }
    std::optional<Seen> box()
    {
        for (auto* child : strip.getChildren())
            for (auto* columns : child->getChildren())
                for (auto* holder : columns->getChildren())
                    for (auto* part : holder->getChildren())
                        if (auto* frame = dynamic_cast<songs::BlockFrame*>(part); frame && frame->isVisible())
                            return Seen{frame->block(), frame->isDone()};
        return std::nullopt;
    }
    juce::String deleteSays() { return test::find(area, "Delete").getButtonText(); }
};
constexpr PatternBlock middleBox{{0, 2}, 1, 2};
} // namespace

TEST_CASE("a right drag to the left from a pattern draws a box around all between, red at first and then green")
{
    BoxRig rig;
    rig.press(right, rig.middleOf(OrderSlot{2, 2}));
    rig.mouse.dragTo(rig.middleOf(OrderSlot{2, 2}).translated(-6, 0));
    CHECK(rig.box() == Seen{{{2, 2}, 2, 2}, false}); // It always holds the pattern where it began.
    rig.mouse.dragTo(rig.middleOf(OrderSlot{3, 0}));
    CHECK(rig.box() == Seen{{{2, 3}, 0, 2}, false}); // Only the first way has to go to the left.
    rig.mouse.dragTo(rig.middleOf(OrderSlot{0, 1}));
    CHECK(rig.box() == Seen{middleBox, false});
    CHECK(rig.boxesInView() == asBefore);
    rig.letGo();
    CHECK(rig.box() == Seen{middleBox, true});
    CHECK(rig.deleteSays() == "DELETE BOX");
    CHECK(rig.order() == asBefore);
    CHECK(rig.selected() == "1");
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("from an empty slot, the left and the right button draw a box in any direction, also from behind the song")
{
    for (const int button : {left, right}) {
        CAPTURE(button);
        for (const auto& [from, to, wanted] :
             {std::tuple{OrderSlot{2, 1}, OrderSlot{3, 0}, PatternBlock{{2, 3}, 0, 1}},
              {OrderSlot{2, 1}, OrderSlot{2, 3}, PatternBlock{{2, 2}, 1, 3}},
              {OrderSlot{0, 3}, OrderSlot{1, 0}, PatternBlock{{0, 1}, 0, 3}},
              {OrderSlot{6, 3}, OrderSlot{2, 2}, PatternBlock{{2, 3}, 2, 3}}}) {
            CAPTURE(from.place);
            CAPTURE(to.place);
            BoxRig rig;
            rig.press(button, rig.middleOf(from));
            rig.mouse.dragTo(rig.middleOf(to));
            CHECK(rig.box() == Seen{wanted, false});
            rig.letGo();
            CHECK(rig.box() == Seen{wanted, true});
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
    REQUIRE(rig.box() == Seen{{{0, 3}, 0, 3}, true});
    CHECK(rig.isGreyedOut("Delete"));
}

TEST_CASE("while there is a box, the buttons for one pattern are greyed out and say why")
{
    BoxRig rig;
    rig.tap(OrderSlot{1, 1});
    rig.draw({2, 2}, {0, 1});
    for (const auto* title : {"New", "Clone", "Repeat", "Lower pattern number", "Higher pattern number"}) {
        CAPTURE(title);
        CHECK(rig.isGreyedOut(title));
        CHECK(rig.tooltip(title).contains("There is a box around patterns. Tap a pattern to end it."));
    }
    rig.tap(OrderSlot{1, 1});
    for (const auto* title : {"New", "Clone", "Repeat", "Lower pattern number", "Higher pattern number"})
        CHECK_FALSE(rig.isGreyedOut(title));
}

TEST_CASE("a click, a group and any change of the song end the box")
{
    BoxRig rig;
    rig.draw({2, 2}, {0, 1});
    REQUIRE(rig.box());
    SUBCASE("a pattern") { rig.tap(OrderSlot{1, 1}); }
    SUBCASE("an empty slot") { rig.tap(OrderSlot{2, 1}); }
    SUBCASE("a number") { rig.tap(1); }
    SUBCASE("behind the last column") { rig.tap(OrderSlot{5, 1}); }
    SUBCASE("a right click")
    {
        rig.press(right, rig.middleOf(OrderSlot{1, 1}));
        rig.letGo();
        CHECK(rig.order() == "00/01/02 03 05/--/06/07 08");
    }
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

TEST_CASE("Escape ends a box that is being drawn, and the one from before stays")
{
    BoxRig rig;
    rig.draw({2, 2}, {0, 1});
    rig.press(right, rig.middleOf(OrderSlot{1, 0}));
    rig.mouse.dragTo(rig.middleOf(OrderSlot{0, 0}));
    CHECK(rig.box() == Seen{{{0, 1}, 0, 0}, false});
    rig.type(juce::KeyPress{juce::KeyPress::escapeKey});
    CHECK(rig.box() == Seen{middleBox, true});
    rig.letGo();
    CHECK(rig.box() == Seen{middleBox, true});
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
    CHECK(rig.box() == Seen{{{0, 1}, 0, 1}, true});
    CHECK_FALSE(rig.app.workspace.group());
    CHECK(rig.app.workspace.isLooping());
    CHECK(rig.selected() == "3");
    rig.runSteps(stepCount);
    CHECK(rig.app.workspace.playhead().place == 2);
    CHECK(rig.box());
}
