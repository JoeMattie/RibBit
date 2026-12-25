#include "../Messages.h"
#include "../controls/Rig.h"
#include "../grid/HiddenWindow.h"
#include "controls/ButtonGrid.h"
#include "controls/ControlsArea.h"
#include "grid/GridArea.h"
#include "options/OptionsArea.h"
#include "shell/Drawer.h"
#include "shell/LargePanel.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
template <typename Kind>
Kind* partOf(juce::Component& parent)
{
    for (auto* child : parent.getChildren()) {
        if (auto* match = dynamic_cast<Kind*>(child))
            return match;
        if (auto* match = partOf<Kind>(*child))
            return match;
    }
    return nullptr;
}

// The whole page in a window that JUCE takes for a real one.
struct PageRig : Rig {
    PageRig() { deliverMessages(); }

    juce::Button& options() { return find(page, "Options"); }
    bool isDrawerOpen() { return partOf<Drawer>(page) != nullptr; }

    void openDrawer()
    {
        clickOn(options());
        REQUIRE(isDrawerOpen());
    }

    void clickOn(juce::Component& target) { clickAt(target, target.getLocalBounds().toFloat().getCentre()); }
    void clickAt(juce::Component& target, juce::Point<float> place)
    {
        window.clickAt(target, place, time += 100);
        deliverMessages();
        deliverChanges();
    }

    void type(const juce::KeyPress& key)
    {
        window.getPeer()->handleKeyPress(key);
        deliverMessages();
    }

    // Until the page takes clicks again.
    static void waitForDoubleClickTime() { juce::Thread::sleep(juce::MouseEvent::getDoubleClickTimeout() + 50); }

    GridArea& grid() { return *partOf<GridArea>(page); }
    juce::Rectangle<int> onPage(juce::Component& part) { return page.getLocalArea(&part, part.getLocalBounds()); }

    void pressText(const juce::String& text)
    {
        juce::TextButton* found = nullptr;
        const std::function<void(juce::Component&)> search = [&](juce::Component& component) {
            for (auto* child : component.getChildren()) {
                if (auto* button = dynamic_cast<juce::TextButton*>(child); button && button->getButtonText() == text)
                    found = button;
                search(*child);
            }
        };
        search(page);
        REQUIRE_MESSAGE(found, "No button says ", text);
        found->onClick();
        deliverMessages();
    }

    PageView page{model};
    HiddenWindow window{page};
    juce::int64 time = juce::Time::currentTimeMillis();
};

const juce::KeyPress escape{juce::KeyPress::escapeKey};
const juce::KeyPress space{juce::KeyPress::spaceKey, {}, ' '};
} // namespace

TEST_CASE("the drawer opens next to its button and hides neither the button nor a note, in every window")
{
    PageRig rig;
    CHECK_FALSE(rig.options().getToggleState());
    rig.openDrawer();
    CHECK(rig.options().getToggleState());

    auto& content = *partOf<OptionsArea>(rig.page);
    for (const juce::Point size : {juce::Point{768, 480}, {1000, 700}, {1280, 800}, {1920, 1200}}) {
        CAPTURE(size.x);
        rig.page.setSize(size.x, size.y);
        const auto drawer = rig.onPage(content), button = rig.onPage(rig.options());
        CHECK(rig.page.getLocalBounds().contains(drawer));
        CHECK_FALSE(drawer.intersects(button));
        CHECK_FALSE(drawer.intersects(rig.onPage(rig.grid())));
        CHECK_FALSE(drawer.intersects(rig.onPage(*partOf<ControlsArea>(rig.page))));
        CHECK(drawer.getY() - button.getBottom() < button.getHeight());
        CHECK(drawer.getX() < button.getX());
        CHECK(drawer.getRight() > button.getRight());
    }
}

TEST_CASE("the drawer stays open while several switches are pressed, and each one works at once")
{
    PageRig rig;
    rig.openDrawer();
    for (const ToggleInfo& info : toggleTable()) {
        INFO(info.label);
        rig.clickOn(find(rig.page, info.label));
        CHECK(rig.app.toggles.isOn(info.toggle) != info.onAtFirst);
        CHECK(rig.isDrawerOpen());
    }
    rig.clickOn(find(rig.page, "Playhead: line"));
    CHECK(rig.app.toggles.playheadStyle() == PlayheadStyle::box);
    rig.clickAt(*partOf<OptionsArea>(rig.page), {3, 3}); // Between the switches.
    CHECK(rig.isDrawerOpen());
}

TEST_CASE("Options again, Escape and a click outside close the drawer, and the song plays on")
{
    PageRig rig;
    rig.app.workspace.togglePlay();
    rig.openDrawer();
    CHECK(rig.app.workspace.isPlaying());

    SUBCASE("Options again")
    {
        rig.clickOn(rig.options());
    }
    SUBCASE("Escape")
    {
        rig.type(escape);
    }
    SUBCASE("Escape while nothing has the focus")
    {
        juce::Component::unfocusAllComponents();
        rig.type(escape);
    }
    SUBCASE("a click on an empty place")
    {
        rig.clickAt(rig.page, {2, 2});
    }
    SUBCASE("a click on Stop")
    {
        rig.clickOn(find(*partOf<ButtonGrid>(rig.page), "Stop"));
    }
    CHECK_FALSE(rig.isDrawerOpen());
    CHECK_FALSE(rig.options().getToggleState());
    CHECK(rig.app.workspace.isPlaying());
}

TEST_CASE("the click that closes the drawer enters and erases nothing, and neither does the next of a double click")
{
    PageRig rig;
    rig.put(3, 10, noteWith(60));
    rig.app.workspace.tapSlot({0, 0});
    const Song before = rig.app.editor.song();
    auto& grid = rig.grid();
    const auto place = grid.slotPlaces().slot({3, 10}).getCentre();

    rig.openDrawer();
    for (int click = 1; click <= 2; ++click) {
        CAPTURE(click);
        rig.clickAt(grid, place);
        CHECK_FALSE(rig.isDrawerOpen());
        CHECK(rig.app.workspace.cursor() == SlotPosition{0, 0});
        CHECK(rig.app.editor.song() == before);
    }
    PageRig::waitForDoubleClickTime();
    rig.clickAt(grid, place);
    CHECK(rig.app.workspace.cursor() == SlotPosition{3, 10});
}

TEST_CASE("while the drawer is open, every key but Escape does what it always does")
{
    PageRig rig;
    rig.openDrawer();
    rig.type(space);
    CHECK(rig.app.workspace.isPlaying());
    rig.type(juce::KeyPress{juce::KeyPress::rightKey});
    CHECK(rig.app.workspace.cursor() == SlotPosition{0, 1});
    CHECK(rig.isDrawerOpen());
}

TEST_CASE("the focus goes into the drawer and back to where it was")
{
    PageRig rig;
    rig.options().grabKeyboardFocus();
    REQUIRE(rig.options().hasKeyboardFocus(false));
    rig.options().onClick();
    CHECK(partOf<Drawer>(rig.page)->hasKeyboardFocus(true));
    rig.type(escape);
    CHECK(rig.options().hasKeyboardFocus(false));
}

TEST_CASE("Escape closes the drawer first and the panel behind it next")
{
    PageRig rig;
    rig.pressText("Mixer");
    rig.openDrawer();
    rig.type(escape);
    CHECK_FALSE(rig.isDrawerOpen());
    REQUIRE(partOf<LargePanel>(rig.page) != nullptr);
    rig.type(escape);
    CHECK(partOf<LargePanel>(rig.page) == nullptr);
}

TEST_CASE("the drawer closes when a panel opens")
{
    PageRig rig;
    rig.openDrawer();
    rig.pressText("Mixer");
    CHECK_FALSE(rig.isDrawerOpen());
    CHECK_FALSE(rig.options().getToggleState());
}

TEST_CASE("Play stays in reach while a panel covers the button grid, and nowhere else")
{
    PageRig rig;
    auto& buttons = *partOf<ButtonGrid>(rig.page);
    auto& controls = *partOf<ControlsArea>(rig.page);
    const auto isPlayInControls = [&] { return find(controls, "Play").isVisible(); };
    CHECK_FALSE(isPlayInControls());

    for (const char* panel : {"Mixer", "Edit", "Sound settings", "About"}) {
        INFO(panel);
        rig.pressText(panel);
        REQUIRE(rig.onPage(*partOf<LargePanel>(rig.page)).contains(rig.onPage(buttons)));
        CHECK(isPlayInControls());
        rig.clickOn(find(controls, "Play"));
        CHECK(rig.app.workspace.isPlaying());
        rig.clickOn(find(controls, "Stop"));
        CHECK_FALSE(rig.app.workspace.isPlaying());
        rig.type(escape);
        CHECK_FALSE(isPlayInControls());
    }
}
