#include "../Messages.h"
#include "../controls/Rig.h"
#include "../HiddenWindow.h"
#include "controls/ControlsArea.h"
#include "controls/LeftShelf.h"
#include "grid/GridArea.h"
#include "mixer/MixerPanel.h"
#include "options/OptionsArea.h"
#include "shell/Drawer.h"
#include "shell/LargePanel.h"

#include <set>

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

    void openWithReturn()
    {
        options().grabKeyboardFocus();
        REQUIRE(options().hasKeyboardFocus(false));
        type(juce::KeyPress{juce::KeyPress::returnKey});
        REQUIRE(isDrawerOpen());
    }

    void pressTab(bool backwards)
    {
        type(juce::KeyPress{juce::KeyPress::tabKey,
                            backwards ? juce::ModifierKeys::shiftModifier : juce::ModifierKeys::noModifiers, 0});
    }

    juce::Component* focused() const { return juce::Component::getCurrentlyFocusedComponent(); }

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
        window.getPeer()->handleKeyUpOrDown(false);
        deliverMessages();
    }

    // Until the page takes clicks again.
    static void waitForDoubleClickTime() { juce::Thread::sleep(juce::MouseEvent::getDoubleClickTimeout() + 50); }

    GridArea& grid() { return *partOf<GridArea>(page); }
    juce::Rectangle<int> onPage(juce::Component& part) { return page.getLocalArea(&part, part.getLocalBounds()); }

    // How many of its corners and its middle a click gets to.
    static constexpr int allPoints = 5;
    int pointsInReach(juce::Component& part)
    {
        const auto place = onPage(part).reduced(2); // Without the pixels that it shares in a small window.
        const auto points = {place.getTopLeft(), place.getTopRight(), place.getBottomLeft(), place.getBottomRight(),
                             place.getCentre()};
        return static_cast<int>(std::ranges::count_if(points, [&](juce::Point<int> point) {
            // JUCE hides a tooltip when the pointer enters it. A lookup alone never moves the pointer.
            if (dynamic_cast<juce::TooltipWindow*>(page.getComponentAt(point)) != nullptr)
                window.getPeer()->handleMouseEvent(juce::MouseInputSource::InputSourceType::mouse,
                                                   window.getLocalPoint(&page, point.toFloat()), {},
                                                   juce::MouseInputSource::defaultPressure,
                                                   juce::MouseInputSource::defaultOrientation, ++time);
            const auto* hit = page.getComponentAt(point);
            return hit == &part || part.isParentOf(hit);
        }));
    }

    void pressText(const juce::String& text)
    {
        juce::Button* found = nullptr;
        const std::function<void(juce::Component&)> search = [&](juce::Component& component) {
            for (auto* child : component.getChildren()) {
                if (!child->isVisible()) // Such as the effects in a rack that is not on the shelf.
                    continue;
                if (auto* button = dynamic_cast<juce::Button*>(child); button && button->getButtonText() == text)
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

std::vector<juce::String> buttonTitlesOnScreen()
{
    std::vector<juce::String> titles;
    for (const ToggleInfo& info : toggleTable())
        titles.push_back(info.label);
    for (const char* title : {"Playhead: line", "Instrument Track Lock Mode", "Settings", "About", "Help"})
        titles.push_back(title);
    return titles;
}
} // namespace

TEST_CASE("the Options drawer opens directly below its button in every window")
{
    PageRig rig;
    CHECK_FALSE(rig.options().getToggleState());
    rig.openDrawer();
    CHECK(rig.options().getToggleState());

    auto& content = *partOf<OptionsArea>(rig.page);
    for (const juce::Point size : {juce::Point{960, 600}, {1000, 700}, {1280, 800}, {1920, 1200}}) {
        CAPTURE(size.x);
        rig.page.setSize(size.x, size.y);
        const auto drawer = rig.onPage(content), button = rig.onPage(rig.options());
        CHECK(rig.page.getLocalBounds().contains(drawer));
        CHECK_FALSE(drawer.intersects(button));
        for (const char* title : {"Write notes", "Automation", "RACK", "Mixer", "Piano", "Instrument Edit", "FX Shelf"})
            CHECK_FALSE(drawer.intersects(rig.onPage(find(rig.page, title))));
        CHECK_FALSE(drawer.intersects(rig.onPage(*partOf<ControlsArea>(rig.page))));
        CHECK(drawer.getY() - button.getBottom() <= look::size::gap * size.x / layout::pageWidth + 1);
        CHECK(drawer.getY() >= button.getBottom());
        CHECK(drawer.getX() < button.getX());
        CHECK(drawer.getRight() > button.getRight());
    }
}

TEST_CASE("the Options drawer stays inside the right edge when Velocity and Offset move its button")
{
    PageRig rig;
    rig.put(0, 1, noteWith(60));
    rig.app.workspace.tapSlot({0, 0});
    rig.openDrawer();
    const auto before = rig.onPage(rig.options());
    rig.type(juce::KeyPress{juce::KeyPress::rightKey});
    REQUIRE(rig.isDrawerOpen());
    const auto button = rig.onPage(rig.options());
    REQUIRE(button.getCentreX() != before.getCentreX());
    const auto drawer = rig.onPage(*partOf<OptionsArea>(rig.page));
    const int rightLimit = rig.page.getWidth() - look::size::gap;
    CHECK(button.getCentreX() + drawer.getWidth() / 2 > rightLimit);
    CHECK(drawer.getRight() == rightLimit);
    CHECK(drawer.getX() >= look::size::gap);
    CHECK_FALSE(drawer.intersects(rig.onPage(find(rig.page, "Write notes"))));
    CHECK(drawer.getX() < button.getX());
    CHECK(drawer.getRight() > button.getRight());
    rig.clickOn(rig.options());
    CHECK_FALSE(rig.isDrawerOpen());
}

TEST_CASE("the Options drawer takes clicks over notes without moving the context bar")
{
    for (const auto size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
        CAPTURE(size.x);
        PageRig rig;
        rig.window.setSize(size.x, size.y);
        rig.page.setSize(size.x, size.y);
        auto& bar = *partOf<ControlsArea>(rig.page);
        const auto before = rig.onPage(bar);
        const auto button = rig.onPage(rig.options());
        auto& grid = rig.grid();
        grid.grabKeyboardFocus();
        rig.openDrawer();
        CHECK(rig.onPage(bar) == before);
        CHECK(rig.onPage(rig.options()) == button);

        auto& control = find(rig.page, "Hear step");
        const bool wasOn = rig.app.toggles.isOn(Toggle::hearStep);
        const auto point = grid.getLocalPoint(&control, control.getLocalBounds().toFloat().getCentre());
        const auto slot = grid.slotPlaces().slotAt(point);
        REQUIRE(slot.has_value());
        rig.put(slot->track, slot->step, noteWith(60));
        rig.app.workspace.tapSlot({0, 0});
        const Song song = rig.app.editor.song();
        rig.clickAt(grid, point);
        CHECK(rig.app.toggles.isOn(Toggle::hearStep) != wasOn);
        REQUIRE(rig.isDrawerOpen());
        CHECK(rig.app.workspace.cursor() == SlotPosition{0, 0});
        CHECK(rig.app.editor.song() == song);

        rig.type(escape);
        REQUIRE_FALSE(rig.isDrawerOpen());
        CHECK(grid.hasKeyboardFocus(false));
        CHECK(rig.onPage(bar) == before);
        rig.clickAt(grid, point);
        CHECK(rig.app.workspace.cursor() == *slot);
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
    rig.type(escape);
    rig.openDrawer();
    for (const ToggleInfo& info : toggleTable()) // It opens again as it was left.
        CHECK(find(rig.page, info.label).getToggleState() != info.onAtFirst);
    rig.clickOn(find(rig.page, "Playhead: line"));
    CHECK(rig.app.toggles.playheadStyle() == PlayheadStyle::box);
    rig.clickAt(*partOf<OptionsArea>(rig.page), {3, 3}); // Between the switches.
    CHECK(rig.isDrawerOpen());
}

TEST_CASE("each switch in the drawer still does its job in the rest of the app")
{
    PageRig rig;
    Workspace& workspace = rig.app.workspace;
    constexpr float silent = 0.001f;
    const auto press = [&rig](const char* name) {
        rig.openDrawer();
        rig.clickOn(find(rig.page, name));
        rig.type(escape);
        REQUIRE_FALSE(rig.isDrawerOpen());
    };
    rig.put(0, 0, noteWith(60));
    rig.put(0, 2, noteWith(64));
    rig.deliverChanges();

    SUBCASE("Auto step moves the cursor on after a note")
    {
        press("Auto step");
        workspace.enterNote(Pitch(72));
        CHECK(workspace.cursor() == SlotPosition{0, 1});
    }
    SUBCASE("Gaps erase, when off, leaves notes under a gap alone")
    {
        press("Gaps erase");
        rig.put(5, 1, noteWith(72));
        workspace.select(SlotRect::spanning({0, 0}, {0, 1}));
        workspace.copy();
        workspace.tapSlot({5, 0});
        workspace.paste();
        CHECK(rig.noteAt(5, 0));
        CHECK(rig.noteAt(5, 1));
    }
    SUBCASE("From start, when off, lets Play carry on from where it stopped")
    {
        press("From start");
        workspace.togglePlay();
        rig.runSteps(5);
        workspace.togglePlay();
        rig.runSteps(1);
        const int stoppedAt = workspace.playhead().step;
        REQUIRE(stoppedAt > 0);
        workspace.togglePlay();
        rig.run(100);
        CHECK(workspace.playhead().step == stoppedAt);
    }
    SUBCASE("Hear tap, when off, keeps a pressed note silent")
    {
        press("Hear tap");
        workspace.hearSlot({0, 2});
        CHECK(rig.run(1000) < silent);
    }
    SUBCASE("Hear step, when off, keeps a step silent")
    {
        press("Hear step");
        workspace.pressStep(2);
        CHECK(rig.run(1000) < silent);
    }
    SUBCASE("Tap instr., when off, lets a click on a note leave the current instrument")
    {
        REQUIRE(rig.app.editor.apply(addInstrument(rig.app.editor.song().instruments.front())).ok());
        rig.put(3, 4, Note{.pitch = Pitch{60}, .instrument = InstrumentNumber{2}});
        const auto clickOnNote = [&] { rig.clickAt(rig.grid(), rig.grid().slotPlaces().slot({3, 4}).getCentre()); };
        press("Tap instr.");
        clickOnNote();
        REQUIRE(workspace.cursor() == SlotPosition{3, 4});
        CHECK(workspace.instrument() == InstrumentNumber{1});
        press("Tap instr.");
        clickOnNote();
        CHECK(workspace.instrument() == InstrumentNumber{2});
    }
    SUBCASE("Vel. to all lets the slider change every selected note")
    {
        press("Vel. to all");
        workspace.select(SlotRect::spanning({0, 0}, {0, 2}));
        workspace.setVelocity(Velocity(30));
        CHECK(rig.noteAt(0, 0)->velocity == Velocity(30));
        CHECK(rig.noteAt(0, 2)->velocity == Velocity(30));
    }
    SUBCASE("Tap jumps makes a tap move the playhead")
    {
        press("Tap jumps");
        workspace.togglePlay();
        rig.runSteps(2);
        workspace.tapSlot({0, 20});
        rig.runSteps(1);
        CHECK(workspace.playhead().step == 20);
    }
    SUBCASE("Playhead goes through the three styles")
    {
        for (const auto& [shown, next] : {std::pair{"Playhead: line", PlayheadStyle::box},
                                          {"Playhead: box", PlayheadStyle::dash},
                                          {"Playhead: dash above", PlayheadStyle::line}}) {
            press(shown);
            CHECK(rig.app.toggles.playheadStyle() == next);
        }
    }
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
        rig.clickOn(find(rig.page, "Stop"));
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
    SUBCASE("right after the drawer has opened") {}
    SUBCASE("after a key")
    {
        rig.type(juce::KeyPress{juce::KeyPress::F12Key}); // Does nothing by itself.
    }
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

TEST_CASE("a click counts at once after Escape has closed the drawer")
{
    PageRig rig;
    rig.openDrawer();
    rig.type(escape);
    REQUIRE_FALSE(rig.isDrawerOpen());
    auto& grid = rig.grid();
    rig.clickAt(grid, grid.slotPlaces().slot({3, 10}).getCentre());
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

TEST_CASE("a screen reader's toggle opens and closes the drawer and the light follows")
{
    PageRig rig;
    const auto toggleByScreenReader = [&rig] {
        auto handler = static_cast<juce::Component&>(rig.options()).createAccessibilityHandler();
        REQUIRE(handler->getActions().invoke(juce::AccessibilityActionType::toggle));
        deliverMessages();
    };
    const auto checkOpen = [&rig] {
        CHECK(rig.isDrawerOpen());
        CHECK(rig.options().getToggleState());
    };
    const auto checkClosed = [&rig] {
        CHECK_FALSE(rig.isDrawerOpen());
        CHECK_FALSE(rig.options().getToggleState());
    };

    SUBCASE("from closed, a toggle opens it and the mouse click after closes it")
    {
        REQUIRE_FALSE(rig.isDrawerOpen());
        REQUIRE_FALSE(rig.options().getToggleState());
        toggleByScreenReader();
        checkOpen();
        rig.clickOn(rig.options());
        checkClosed();
    }
    SUBCASE("from open, a toggle closes it and the mouse click after opens it")
    {
        rig.openDrawer();
        REQUIRE(rig.isDrawerOpen());
        REQUIRE(rig.options().getToggleState());
        toggleByScreenReader();
        checkClosed();
        rig.clickOn(rig.options());
        checkOpen();
    }
    SUBCASE("two toggles in a row open and close it, and the mouse works after each")
    {
        REQUIRE_FALSE(rig.isDrawerOpen());
        toggleByScreenReader();
        checkOpen();
        toggleByScreenReader();
        checkClosed();
        toggleByScreenReader();
        checkOpen();
        rig.clickOn(rig.options());
        checkClosed();
        rig.clickOn(rig.options());
        checkOpen();
        toggleByScreenReader();
        checkClosed();
        rig.clickOn(rig.options());
        checkOpen();
    }
}

TEST_CASE("Tab goes through the fifteen buttons of the open drawer and stays inside it")
{
    PageRig rig;
    const auto titles = buttonTitlesOnScreen();
    constexpr int count = 15;
    REQUIRE(titles.size() == static_cast<size_t>(count));

    SUBCASE("Tab reaches them in screen order and then starts again with the first")
    {
        rig.openWithReturn();
        CHECK(partOf<Drawer>(rig.page)->hasKeyboardFocus(false));

        std::vector<bool> before;
        for (const ToggleInfo& info : toggleTable())
            before.push_back(rig.app.toggles.isOn(info.toggle));
        const PlayheadStyle styleBefore = rig.app.toggles.playheadStyle();
        rig.type(juce::KeyPress{juce::KeyPress::returnKey});
        CHECK(rig.isDrawerOpen());
        for (size_t index = 0; index < toggleTable().size(); ++index)
            CHECK(rig.app.toggles.isOn(toggleTable()[index].toggle) == before[index]);
        CHECK(rig.app.toggles.playheadStyle() == styleBefore);

        for (int press = 0; press <= count; ++press) {
            const auto& expected = titles[static_cast<size_t>(press % count)];
            CAPTURE(press);
            CAPTURE(expected);
            rig.pressTab(false);
            CHECK(rig.isDrawerOpen());
            CHECK(partOf<OptionsArea>(rig.page)->hasKeyboardFocus(true));
            CHECK(rig.focused() == &find(rig.page, expected));
        }
    }
    SUBCASE("Shift+Tab goes the other way and stays inside")
    {
        rig.openWithReturn();
        for (int press = 0; press <= count; ++press) {
            const auto& expected = titles[static_cast<size_t>(count - 1 - press % count)];
            CAPTURE(press);
            CAPTURE(expected);
            rig.pressTab(true);
            CHECK(rig.isDrawerOpen());
            CHECK(partOf<OptionsArea>(rig.page)->hasKeyboardFocus(true));
            CHECK(rig.focused() == &find(rig.page, expected));
        }
    }
    SUBCASE("Return presses the button with the focus and Escape gives the focus back")
    {
        rig.openWithReturn();
        rig.pressTab(false);
        rig.pressTab(false);
        REQUIRE(rig.focused() == &find(rig.page, "Gaps erase"));
        const auto& info = toggleInfo(Toggle::pastedGapsErase);
        const bool before = rig.app.toggles.isOn(info.toggle);
        rig.type(juce::KeyPress{juce::KeyPress::returnKey});
        CHECK(rig.app.toggles.isOn(info.toggle) != before);
        CHECK(find(rig.page, "Gaps erase").getToggleState() == rig.app.toggles.isOn(info.toggle));
        CHECK(rig.isDrawerOpen());
        rig.type(escape);
        CHECK_FALSE(rig.isDrawerOpen());
        CHECK(rig.options().hasKeyboardFocus(false));
    }
    SUBCASE("Escape closes from a button and Space is still Play while a button has the focus")
    {
        rig.openWithReturn();
        rig.pressTab(false);
        REQUIRE(rig.focused() == &find(rig.page, titles[0]));
        rig.type(space);
        CHECK(rig.app.workspace.isPlaying());
        CHECK(rig.isDrawerOpen());
        rig.type(escape);
        CHECK_FALSE(rig.isDrawerOpen());
        CHECK(rig.options().hasKeyboardFocus(false));
    }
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
    rig.options().onClick(); // The mixer covers it, so only a screen reader gets there.
    REQUIRE(rig.isDrawerOpen());
    rig.type(escape);
    CHECK_FALSE(rig.isDrawerOpen());
    REQUIRE(partOf<LargePanel>(rig.page) != nullptr);
    rig.type(escape);
    CHECK(partOf<LargePanel>(rig.page) == nullptr);
}

TEST_CASE("Options stays available above a panel and closes the drawer without closing the panel")
{
    PageRig rig;
    SUBCASE("the Synth page")
    {
        rig.pressText("Edit");
    }
    SUBCASE("the mixer")
    {
        rig.pressText("Mixer");
    }
    const auto place = rig.onPage(rig.options()).getCentre();
    REQUIRE(rig.page.getComponentAt(place) == &rig.options());
    rig.options().onClick(); // As a screen reader does.
    REQUIRE(rig.isDrawerOpen());
    CHECK(rig.page.getComponentAt(place) == &rig.options());
    rig.clickAt(rig.page, place.toFloat());
    CHECK_FALSE(rig.isDrawerOpen());
    CHECK(partOf<LargePanel>(rig.page) != nullptr);
}

TEST_CASE("the drawer closes when a panel opens")
{
    PageRig rig;
    rig.openDrawer();
    rig.pressText("Mixer");
    CHECK_FALSE(rig.isDrawerOpen());
    CHECK_FALSE(rig.options().getToggleState());
}

TEST_CASE("Play stands in one place, whatever is open, and nothing covers it")
{
    PageRig rig;
    const auto play = [&]() -> juce::Button& {
        return find(rig.page, rig.app.workspace.isPlaying() ? "Stop" : "Play");
    };
    const auto checkThatPlayWorks = [&] {
        for (const bool shouldPlay : {true, false}) {
            CHECK(rig.page.getComponentAt(rig.onPage(play()).getCentre()) == &play());
            rig.clickOn(play());
            CHECK(rig.app.workspace.isPlaying() == shouldPlay);
        }
        for (const bool shouldPlay : {true, false}) {
            rig.type(space);
            rig.window.getPeer()->handleKeyUpOrDown(false);
            CHECK(rig.app.workspace.isPlaying() == shouldPlay);
        }
    };

    for (const juce::Point size : {juce::Point{960, 600}, {1280, 800}}) {
        CAPTURE(size.x);
        rig.page.setSize(size.x, size.y);
        rig.window.setSize(size.x, size.y);
        const auto place = rig.onPage(play());
        checkThatPlayWorks();
        for (const char* panel : {"Mixer", "Edit", "Settings", "About"}) {
            CAPTURE(juce::String{panel});
            rig.openDrawer(); // Two of the panels are in there.
            rig.pressText(panel);
            CHECK_FALSE(rig.isDrawerOpen());
            REQUIRE(partOf<LargePanel>(rig.page) != nullptr);
            CHECK(rig.onPage(play()) == place);
            checkThatPlayWorks();
            rig.type(escape);
            REQUIRE(partOf<LargePanel>(rig.page) == nullptr);
        }
    }
}

TEST_CASE("Undo and Redo work beside every panel, and leave it open")
{
    PageRig rig;
    rig.put(0, 0, noteWith(60));
    const auto checkThatBothWork = [&] {
        rig.clickOn(find(rig.page, "Undo"));
        CHECK_FALSE(rig.noteAt(0, 0));
        rig.clickOn(find(rig.page, "Redo"));
        CHECK(rig.noteAt(0, 0));
    };

    for (const juce::Point size : {juce::Point{960, 600}, {1280, 800}}) {
        CAPTURE(size.x);
        rig.page.setSize(size.x, size.y);
        rig.window.setSize(size.x, size.y);
        checkThatBothWork();
        for (const char* panel : {"Mixer", "Edit", "Settings", "About"}) {
            CAPTURE(juce::String{panel});
            rig.openDrawer(); // Two of the panels are in there.
            rig.pressText(panel);
            REQUIRE(partOf<LargePanel>(rig.page) != nullptr);
            checkThatBothWork();
            CHECK(partOf<LargePanel>(rig.page) != nullptr);
            rig.type(escape);
            REQUIRE(partOf<LargePanel>(rig.page) == nullptr);
        }
    }
}

TEST_CASE("the persistent control row stays in reach beside every panel")
{
    PageRig rig;
    auto& controls = *partOf<ControlsArea>(rig.page);
    std::vector<juce::Component*> parts;
    for (auto* child : controls.getChildren())
        if (child->isVisible())
            parts.push_back(child);
    const auto places = [&] {
        std::vector<juce::Rectangle<int>> found;
        for (auto* part : parts)
            found.push_back(rig.onPage(*part));
        return found;
    };

    for (const juce::Point size :
         {juce::Point{960, 600}, {960, 1600}, {1000, 900}, {1280, 800}, {1920, 1200}, {2560, 1080}, {3440, 700}}) {
        CAPTURE(size.x);
        rig.page.setSize(size.x, size.y);
        rig.window.setSize(size.x, size.y);
        const auto before = places();
        for (std::size_t index = 0; index < parts.size(); ++index) {
            INFO(parts[index]->getTitle(), parts[index]->getName());
            CHECK(rig.page.getLocalBounds().contains(before[index]));
            CHECK(rig.pointsInReach(*parts[index]) == rig.allPoints);
        }
        for (const char* panel : {"Mixer", "Edit", "Settings", "About"}) {
            CAPTURE(juce::String{panel});
            rig.openDrawer(); // Two of the panels are in there.
            rig.pressText(panel);
            REQUIRE(partOf<LargePanel>(rig.page) != nullptr);
            CHECK(places() == before);
            auto& options = rig.options();
            auto* tips = partOf<juce::TooltipWindow>(rig.page);
            tips->displayTip(options.getScreenBounds().getCentre(), options.getTooltip());
            for (auto* part : parts) {
                INFO(part->getTitle(), part->getName());
                CHECK(rig.pointsInReach(*part) == rig.allPoints);
            }
            rig.type(escape);
            REQUIRE(partOf<LargePanel>(rig.page) == nullptr);
        }
    }
}

TEST_CASE("the playing bank stays in reach with Mixer and gives way to footer panels")
{
    PageRig rig;
    auto& shelf = *partOf<LeftShelf>(rig.page);
    std::vector<juce::Button*> buttons; // The list of what an automation note changes is no part of the rows.
    for (auto* child : shelf.getChildren())
        if (auto* button = dynamic_cast<juce::Button*>(child); button && button->isVisible())
            buttons.push_back(button);
    std::set<int> rows; // Where they begin.
    for (const auto* button : buttons)
        rows.insert(button->getY());
    REQUIRE(rows.size() == 4);
    REQUIRE(buttons.size() == 16);

    for (const juce::Point size : {juce::Point{960, 600}, {1280, 800}, {2560, 1080}}) {
        CAPTURE(size.x);
        rig.page.setSize(size.x, size.y);
        rig.window.setSize(size.x, size.y);
        for (const char* panel : {"Mixer", "Edit", "Settings", "About"}) {
            CAPTURE(juce::String{panel});
            rig.openDrawer(); // Two of the panels are in there.
            rig.pressText(panel);
            REQUIRE(partOf<LargePanel>(rig.page) != nullptr);
            for (auto* button : buttons) {
                INFO(button->getTitle());
                CHECK(rig.pointsInReach(*button) == (juce::String{panel} == "Mixer" ? rig.allPoints : 0));
            }
            rig.type(escape);
            REQUIRE(partOf<LargePanel>(rig.page) == nullptr);
        }
    }
}

TEST_CASE("closing Instrument Edit leaves the Mixer in place")
{
    PageRig rig;
    rig.pressText("Mixer");
    REQUIRE(partOf<MixerPanel>(rig.page) != nullptr);
    rig.pressText("Edit");
    REQUIRE(partOf<MixerPanel>(rig.page) != nullptr);
    rig.pressText("Piano");
    CHECK(partOf<MixerPanel>(rig.page) != nullptr);
    rig.pressText("Mixer");
    CHECK(partOf<LargePanel>(rig.page) == nullptr);
}

TEST_CASE("only one button says Play")
{
    PageRig rig;
    int found = 0;
    const std::function<void(juce::Component&)> search = [&](juce::Component& component) {
        for (auto* child : component.getChildren()) {
            if (auto* button = dynamic_cast<juce::Button*>(child); button && button->getButtonText() == "Play")
                ++found;
            search(*child);
        }
    };
    search(rig.page);
    CHECK(found == 1);
}
