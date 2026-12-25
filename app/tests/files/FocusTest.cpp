// Where the keyboard is while something lies over the page.

#include "QuickPage.h"
#include "grid/GridArea.h"

using namespace iconsequence;
using test::partOf;

namespace {
const juce::KeyPress tab{juce::KeyPress::tabKey}, tabBack{juce::KeyPress::tabKey, juce::ModifierKeys::shiftModifier, 0},
    returnKey{juce::KeyPress::returnKey}, escape{juce::KeyPress::escapeKey}, rightKey{juce::KeyPress::rightKey},
    deleteKey{juce::KeyPress::deleteKey};

struct FocusPage : test::QuickPage {
    static juce::Component* focused() { return juce::Component::getCurrentlyFocusedComponent(); }
    LargePanel* panel() { return partOf<LargePanel>(page); }
    bool isInPanel() { return panel() != nullptr && panel()->hasKeyboardFocus(true); }

    // With the keyboard, from the button that has it then.
    void open(const juce::String& name)
    {
        const auto isInDrawer = name == "Sound settings" || name == "About";
        opener = isInDrawer ? &test::find<juce::Button>(page, "Options") : &button(name);
        opener->grabKeyboardFocus();
        type(returnKey);
        if (isInDrawer)
            click(placeOf(button(name)));
        REQUIRE(panel() != nullptr);
    }
    void clickInGrid(int track, int step)
    {
        auto& grid = *partOf<GridArea>(page);
        const auto slot = grid.slotPlaces().slot({track, step}).getCentre();
        click(page.getLocalPoint(&grid, slot).toInt());
    }

    juce::Button* opener = nullptr;
};

const auto windows = {"Song", "Mixer", "Edit", "Sound settings", "About"};
} // namespace

TEST_CASE("Tab goes round inside a window or a panel, and never to the page behind")
{
    constexpr int moreThanItHas = 70;
    for (const auto* name : windows)
        for (const auto& key : {tab, tabBack}) {
            CAPTURE(name);
            CAPTURE(key.getTextDescription());
            FocusPage rig;
            rig.open(name);
            CHECK(rig.isInPanel());
            std::set<juce::Component*> reached;
            bool wasAlwaysInside = true;
            for (int press = 0; press < moreThanItHas; ++press) {
                rig.type(key);
                wasAlwaysInside = wasAlwaysInside && rig.isInPanel();
                reached.insert(rig.focused());
            }
            CHECK(wasAlwaysInside);
            CHECK_FALSE(reached.contains(rig.panel()));
            const auto inside = juce::KeyboardFocusTraverser{}.getAllComponents(rig.panel());
            CHECK(reached == std::set<juce::Component*>(inside.begin(), inside.end()));
        }
}

TEST_CASE("Return after Tab in a window presses nothing behind it")
{
    for (const int presses : {8, 15}) {
        CAPTURE(presses);
        FocusPage rig;
        rig.put(0, 0, Note{Pitch{60}, InstrumentNumber{1}, Velocity{100}});
        REQUIRE(rig.app.workspace.cursor() == SlotPosition{});
        rig.open("Song");
        for (int press = 0; press < presses; ++press)
            rig.type(tab);
        rig.type(returnKey);
        CHECK(std::holds_alternative<Note>(rig.app.workspace.shownSlot({0, 0})));
    }
}

TEST_CASE("beside a panel the grid keeps its keys, and Tab goes into the panel")
{
    for (const auto* name : {"Mixer", "Edit", "Sound settings", "About"}) {
        CAPTURE(name);
        FocusPage rig;
        rig.put(2, 5, Note{Pitch{60}, InstrumentNumber{1}, Velocity{100}});
        rig.open(name);
        rig.clickInGrid(2, 4);
        REQUIRE(partOf<GridArea>(rig.page)->hasKeyboardFocus(true));
        rig.type(rightKey);
        CHECK(rig.app.workspace.cursor() == SlotPosition{2, 5});
        rig.type(deleteKey);
        CHECK(rig.app.workspace.shownSlot({2, 5}) == Slot{});
        CHECK(rig.panel() != nullptr);
        rig.type(tab);
        CHECK(rig.isInPanel());
    }
}

TEST_CASE("Escape closes a panel from the grid too, and also when nothing has the keyboard")
{
    for (const auto* name : windows)
        for (const bool isInGrid : {true, false}) {
            if (isInGrid && juce::String(name) == "Song")
                continue; // It lies over the grid.
            CAPTURE(name);
            CAPTURE(isInGrid);
            FocusPage rig;
            rig.open(name);
            if (isInGrid)
                rig.clickInGrid(2, 4);
            else
                juce::Component::unfocusAllComponents();
            rig.type(escape);
            CHECK(rig.panel() == nullptr);
            CHECK(partOf<GridArea>(rig.page)->hasKeyboardFocus(true) == isInGrid);
        }
}

TEST_CASE("when a window or a panel closes, the keyboard goes back to where it was")
{
    for (const auto* name : windows)
        for (const int presses : {0, 2}) {
            CAPTURE(name);
            CAPTURE(presses);
            FocusPage rig;
            rig.open(name);
            for (int press = 0; press < presses; ++press)
                rig.type(tab);
            rig.type(escape);
            REQUIRE(rig.panel() == nullptr);
            CHECK(rig.focused() == rig.opener);
        }
}

TEST_CASE("the keyboard goes back to where it was before the first of two panels")
{
    FocusPage rig;
    rig.open("Edit");
    rig.button("Mixer").onClick(); // Without taking the keyboard, as from a screen reader.
    rig.settle();
    REQUIRE(rig.panel()->getTitle() == "Mixer");
    CHECK(rig.isInPanel());
    rig.type(escape);
    CHECK(rig.focused() == rig.opener);
}

TEST_CASE("when nothing had the keyboard before a window, nothing has it afterwards")
{
    FocusPage rig;
    juce::Component::unfocusAllComponents();
    rig.button("Song").onClick();
    rig.settle();
    REQUIRE(rig.isInPanel());
    rig.type(escape);
    REQUIRE(rig.panel() == nullptr);
    CHECK(rig.focused() == nullptr);
}
