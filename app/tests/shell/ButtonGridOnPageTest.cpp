#include "../Messages.h"
#include "../controls/Rig.h"
#include "../grid/HiddenWindow.h"
#include "controls/ToolButton.h"
#include "grid/GridArea.h"
#include "shell/LargePanel.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
const juce::String cloneTitle = "Clone notes", selectTitle = "Select between two slots";
constexpr SlotPosition start{1, 4};
constexpr auto pen = juce::MouseInputSource::InputSourceType::pen; // JUCE knows no fingers on a Mac.

// The page in a window that JUCE takes for a real one, with the cursor on a note.
struct PageWithButtons : Rig {
    PageWithButtons()
    {
        put(start.track, start.step, noteWith(60));
        put(4, 9, noteWith(67));
        workspace.tapSlot(start);
        song = app.editor.song();
        window.clickAt(page, {1.0f, 1.0f}, 1, pen); // The first event of a new source can be lost.
        deliverMessages();
    }

    void clickAt(juce::Component& target, juce::Point<float> place)
    {
        window.clickAt(target, place, time += 1000); // Far apart, so no click counts as the second of a double click.
        deliverMessages();
    }
    void clickButton(const juce::String& title)
    {
        auto& button = find(page, title);
        clickAt(button, button.getLocalBounds().toFloat().getCentre());
    }
    // As a second finger does, beside the mouse, which may still hold something.
    void touchButton(const juce::String& title)
    {
        auto& button = find(page, title);
        window.clickAt(button, button.getLocalBounds().toFloat().getCentre(), time += 1000, pen);
        deliverMessages();
    }
    juce::Point<float> centreOf(SlotPosition slot) { return grid.slotPlaces().slot(slot).getCentre(); }
    void pressSlot(SlotPosition slot)
    {
        window.pressAt(grid, centreOf(slot), time += 1000);
        deliverMessages();
        REQUIRE(workspace.isGridHeld());
    }
    void releaseSlot(SlotPosition slot)
    {
        window.releaseAt(grid, centreOf(slot), time += 1000);
        deliverMessages();
        CHECK_FALSE(workspace.isGridHeld());
    }
    // Every part of the page of this kind, however deep.
    template <typename Kind>
    std::vector<Kind*> all()
    {
        std::vector<Kind*> found;
        const std::function<void(juce::Component&)> search = [&](juce::Component& component) {
            for (auto* child : component.getChildren()) {
                if (auto* match = dynamic_cast<Kind*>(child))
                    found.push_back(match);
                search(*child);
            }
        };
        search(page);
        return found;
    }
    bool isPanelOpen() { return !all<LargePanel>().empty(); }

    void clickSlot(SlotPosition slot) { clickAt(grid, centreOf(slot)); }

    void type(int keyCode)
    {
        window.getPeer()->handleKeyPress(juce::KeyPress{keyCode});
        deliverMessages();
    }
    void pressWithReturn(const juce::String& title)
    {
        auto& button = find(page, title);
        button.grabKeyboardFocus();
        REQUIRE(button.hasKeyboardFocus(false));
        type(juce::KeyPress::returnKey);
    }

    Workspace& workspace = app.workspace;
    PageView page{model};
    HiddenWindow window{page};
    GridArea& grid = find<GridArea>(page, "Grid");
    Song song = app.editor.song();
    juce::int64 time = juce::Time::currentTimeMillis();
};
} // namespace

TEST_CASE("on the page, Select takes everything between the cursor and a clicked slot")
{
    PageWithButtons rig;
    rig.clickButton(selectTitle);
    CHECK(rig.workspace.isSelecting());
    rig.clickSlot({4, 9});
    CHECK(rig.workspace.selection() == SlotRect::single(start));
    rig.clickButton(selectTitle);
    CHECK(rig.workspace.selection() == SlotRect::spanning(start, {4, 9}));
    CHECK_FALSE(rig.workspace.isHalfDone());
    CHECK(rig.app.editor.song() == rig.song);
}

TEST_CASE("on the page, the two Step buttons move the second corner of Select")
{
    PageWithButtons rig;
    rig.clickButton(selectTitle);
    for (const char* title : {"Step forward", "Step forward", "Step forward", "Step back"})
        rig.clickButton(title);
    rig.clickButton(selectTitle);
    CHECK(rig.workspace.selection() == SlotRect::spanning(start, {1, 6}));
}

TEST_CASE("Select can be used with the keyboard alone, also while its button has the focus")
{
    PageWithButtons rig;
    rig.pressWithReturn(selectTitle);
    REQUIRE(rig.workspace.isSelecting());
    for (const int key : {juce::KeyPress::rightKey, juce::KeyPress::rightKey, juce::KeyPress::downKey})
        rig.type(key);

    SUBCASE("a second press selects")
    {
        rig.pressWithReturn(selectTitle);
        CHECK(rig.workspace.selection() == SlotRect::spanning(start, {2, 6}));
    }
    SUBCASE("Escape puts back what was selected")
    {
        rig.type(juce::KeyPress::escapeKey);
        CHECK(rig.workspace.selection() == SlotRect::single(start));
    }
    CHECK_FALSE(rig.workspace.isHalfDone());
    CHECK(find(rig.page, selectTitle).hasKeyboardFocus(false));
}

TEST_CASE("Escape ends Clone while its button has the focus")
{
    PageWithButtons rig;
    rig.pressWithReturn(cloneTitle);
    REQUIRE(rig.workspace.isCloning());
    rig.type(juce::KeyPress::escapeKey);
    CHECK_FALSE(rig.workspace.isHalfDone());
    CHECK(rig.app.editor.song() == rig.song);
}

TEST_CASE("on the page, Clone to the right goes on with every click")
{
    PageWithButtons rig;
    rig.clickButton("Clone notes to the right");
    rig.clickButton("Clone notes to the right");
    for (const int step : {5, 6})
        CHECK(rig.at(start.track, step) == rig.at(start.track, start.step));
    CHECK(rig.workspace.selection() == SlotRect::single({1, 6}));
}

TEST_CASE("a second finger on Clone or Select ends what the mouse holds on the grid, and starts nothing")
{
    for (const auto& [waiting, pressed] : {std::pair{cloneTitle, cloneTitle},
                                           {cloneTitle, selectTitle},
                                           {selectTitle, selectTitle},
                                           {selectTitle, cloneTitle}}) {
        CAPTURE(waiting);
        CAPTURE(pressed);
        PageWithButtons rig;
        constexpr SlotPosition target{4, 12};
        const SlotRect selected = rig.workspace.selection();
        rig.clickButton(waiting);
        rig.pressSlot(target);
        REQUIRE(rig.workspace.isHalfDone());
        rig.touchButton(pressed);
        CHECK_FALSE(rig.workspace.isHalfDone());
        rig.releaseSlot(target);
        CHECK_FALSE(rig.workspace.isHalfDone());
        CHECK(rig.app.editor.song() == rig.song);
        CHECK(rig.workspace.selection() == selected);
        rig.clickButton(pressed);
        CHECK(rig.workspace.isHalfDone()); // The next press counts again.
    }
}

TEST_CASE("a second finger on Step moves the corner that the mouse holds, and the release puts it under the mouse")
{
    PageWithButtons rig;
    constexpr SlotPosition target{4, 12};
    rig.clickButton(selectTitle);
    rig.pressSlot(target);
    for (const auto& [title, step] : {std::pair{"Step forward", 13}, {"Step forward", 14}, {"Step back", 13}}) {
        rig.touchButton(title);
        CHECK(rig.workspace.openSelection()->to == SlotPosition{4, step});
    }
    rig.releaseSlot(target);
    REQUIRE(rig.workspace.isSelecting());
    rig.clickButton("Step forward");
    rig.clickButton(selectTitle);
    CHECK(rig.workspace.selection() == SlotRect::spanning(start, {4, 13}));
    CHECK(rig.app.editor.song() == rig.song);
}

TEST_CASE("the first row of the button grid works while the mixer is open")
{
    PageWithButtons rig;
    rig.clickButton("Mixer");
    REQUIRE(rig.isPanelOpen());
    rig.clickButton("Clone notes to the right");
    CHECK(rig.at(start.track, 5) == rig.at(start.track, start.step));
    rig.clickButton("Step forward");
    CHECK(rig.workspace.cursor() == SlotPosition{1, 6});
    rig.clickButton("Step back");
    rig.clickButton("Clear");
    CHECK(rig.app.editor.song() == rig.song);
    CHECK(rig.isPanelOpen());
}

TEST_CASE("beside the open mixer, Escape first ends Clone and then closes the mixer")
{
    PageWithButtons rig;
    rig.clickButton("Mixer");
    rig.clickButton(cloneTitle);
    REQUIRE(rig.workspace.isCloning());
    rig.type(juce::KeyPress::escapeKey);
    CHECK_FALSE(rig.workspace.isHalfDone());
    CHECK(rig.isPanelOpen());
    rig.type(juce::KeyPress::escapeKey);
    CHECK_FALSE(rig.isPanelOpen());
}

TEST_CASE("a panel covers a button as a whole or not at all")
{
    struct WithoutTitle final : juce::Component, PanelWithoutTitle {};
    for (const bool hasTitle : {false, true}) {
        CAPTURE(hasTitle);
        PageWithButtons rig;
        const auto hosts = rig.all<PanelHost>();
        REQUIRE(hosts.size() == 1);
        std::unique_ptr<juce::Component> content = std::make_unique<juce::Component>();
        if (!hasTitle)
            content = std::make_unique<WithoutTitle>();
        const auto buttons = rig.all<ToolButton>();
        hosts.front()->openPanel("Test", std::move(content));
        REQUIRE(rig.isPanelOpen());
        auto& panel = *rig.all<LargePanel>().front();

        int covered = 0;
        for (auto* button : buttons) {
            CAPTURE(button->getTitle());
            const auto isCovered = [&](juce::Point<int> corner) {
                const auto place = panel.getLocalPoint(button, corner);
                return panel.hitTest(place.x, place.y);
            };
            const auto area = button->getLocalBounds();
            const bool isTopCovered = isCovered(area.getTopLeft());
            covered += isTopCovered ? 1 : 0;
            CHECK(isCovered({area.getRight() - 1, 0}) == isTopCovered);
            CHECK(isCovered({0, area.getBottom() - 1}) == isTopCovered);
            CHECK(isCovered({area.getRight() - 1, area.getBottom() - 1}) == isTopCovered);
        }
        CHECK(covered >= (hasTitle ? 20 : 15));
    }
}
