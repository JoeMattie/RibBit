// A drag of a pattern with the right button that begins to the right: it repeats the pattern where it is let go.

#include "SongRig.h"

#include "core/edit/SongCommands.h"

using namespace iconsequence;
using test::ColumnNumbers;
using test::SongRig;
using Columns = std::vector<ColumnNumbers>;
using Mods = juce::ModifierKeys;

namespace {
constexpr int left = Mods::leftButtonModifier, right = Mods::rightButtonModifier;
constexpr int none = -1;
constexpr OrderSlot from{1, 1};
const Columns three{{0, 1}, {4, 5}, {8, none, 9}};

struct RepeatRig : SongRig {
    explicit RepeatRig(const Columns& columns = three) : SongRig(columns) {}

    void begin(int keys = 0)
    {
        mouse.held = Mods{right | keys};
        mouse.press(middleOf(from));
        mouse.dragTo(middleOf(from).translated(6, 0));
    }
    void letGo()
    {
        mouse.release();
        mouse.held = Mods{left};
        deliverChanges();
    }
    void repeatTo(juce::Point<float> point, int keys = 0)
    {
        begin(keys);
        mouse.dragTo(point);
        letGo();
    }

    template <typename Kind>
    Kind* onTop()
    {
        for (auto* child : strip.getChildren())
            for (auto* columns : child->getChildren())
                for (auto* holder : columns->getChildren())
                    for (auto* box : holder->getChildren())
                        if (auto* found = dynamic_cast<Kind*>(box); found && found->isAlwaysOnTop())
                            return found->isVisible() ? found : nullptr;
        return nullptr;
    }
};
} // namespace

TEST_CASE("a right drag repeats a pattern in the one slot where it is let go, and what was there is replaced")
{
    for (const OrderSlot to : {OrderSlot{0, 0}, {0, 3}, {1, 3}, {2, 1}, {2, 2}, {3, 0}})
        for (const int keys : {0, int{Mods::ctrlModifier}, int{Mods::shiftModifier}})
            for (const auto action : {DragAction::move, DragAction::copy}) {
                CAPTURE(to.place);
                CAPTURE(to.row);
                CAPTURE(keys);
                auto expected = three;
                for (auto& column : expected)
                    column.resize(rowCount, none);
                if (to.place == std::ssize(expected))
                    expected.push_back({none, none, none, none});
                expected.at(static_cast<std::size_t>(to.place)).at(static_cast<std::size_t>(to.row)) = 5;

                RepeatRig rig;
                rig.app.workspace.setDragAction(action);
                rig.begin(keys);
                rig.mouse.dragTo(rig.middleOf(OrderSlot{2, 0})); // On the way, nothing changes.
                rig.mouse.dragTo(rig.middleOf(to));
                const auto* mark = rig.onTop<songs::DropMark>();
                REQUIRE(mark);
                CHECK(mark->target() == songs::CopyTarget{to});
                CHECK(mark->copies() == CopyOfPattern::withSameNumber);
                CHECK(rig.onTop<songs::SlotBox>()->face().number == 5);
                rig.letGo();
                CHECK(rig.order() == test::orderAsText(test::songWithColumns(expected)));
                CHECK(rig.selected() == std::to_string(to.place + 1) + ":" + std::to_string(to.row + 1));
                rig.undo();
                CHECK(rig.order() == "00/01 04/05 08/--/09");
                CHECK_FALSE(rig.app.editor.canUndo());
            }
}

TEST_CASE("a right drag that ends between two columns gives the pattern a column of its own there")
{
    for (int place = 0; place <= std::ssize(three); ++place) {
        CAPTURE(place);
        RepeatRig rig;
        rig.begin();
        const auto middleOfSlot = static_cast<float>(songs::SlotBox::width / 2);
        const auto border = rig.middleOf(OrderSlot{place, 2}).translated(-middleOfSlot, 0);
        rig.mouse.dragTo(border);
        REQUIRE(rig.onTop<songs::DropMark>());
        CHECK(rig.onTop<songs::DropMark>()->target() == songs::CopyTarget{{place, 2}, true}); // At once
        rig.letGo();
        auto expected = three;
        expected.insert(expected.begin() + place, ColumnNumbers{none, none, 5});
        CHECK(rig.order() == test::orderAsText(test::songWithColumns(expected)));
        CHECK(rig.selected() == std::to_string(place + 1) + ":3");
    }
}

TEST_CASE("a right drag that comes back, or that Escape ends, changes nothing and takes nothing out")
{
    RepeatRig rig;
    rig.repeatTo(rig.middleOf(from));
    CHECK(rig.order() == "00/01 04/05 08/--/09");

    rig.begin();
    rig.mouse.dragTo(rig.middleOf(OrderSlot{2, 1}));
    rig.type(juce::KeyPress{juce::KeyPress::escapeKey});
    CHECK_FALSE(rig.onTop<songs::DropMark>());
    rig.letGo();
    CHECK(rig.order() == "00/01 04/05 08/--/09");
    CHECK_FALSE(rig.app.editor.canUndo());

    rig.mouse.held = Mods{right}; // A click still takes it out.
    rig.tap(from);
    CHECK(rig.order() == "00/01 04 08/--/09");
}

TEST_CASE("while Loop plays, a right drag into another column leaves the screen and the music where they are")
{
    RepeatRig rig;
    rig.tap(OrderSlot{0, 0});
    rig.app.workspace.setLooping(true);
    rig.app.workspace.togglePlay();
    rig.runSteps(3);
    rig.repeatTo(rig.middleOf(OrderSlot{2, 1}));
    CHECK(rig.order() == "00/01 04/05 08/05/09");
    CHECK(rig.selected() == "1:1");
    rig.runSteps(stepCount);
    CHECK(rig.app.workspace.playhead().place == 0);
}
