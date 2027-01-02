#include "../AtGitHub.h"
#include "../HiddenWindow.h"
#include "SongRig.h"
#include "grid/GridArea.h"

#include "core/edit/SongCommands.h"

#include <algorithm>
#include <chrono>
#include <iostream>

using namespace iconsequence;
using test::SongRig;

namespace {
// Saves an image for people to look at, when ICONSEQUENCE_PICTURES names a folder.
void keepToLookAt(juce::Component& component, const juce::String& name, float scale = 2.0f)
{
    const auto folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    if (folder.isEmpty())
        return;
    const auto image = component.createComponentSnapshot(component.getLocalBounds(), true, scale);
    const auto file = juce::File{folder}.getChildFile(name + ".png");
    file.deleteFile();
    juce::FileOutputStream stream{file};
    REQUIRE(stream.openedOk());
    REQUIRE(juce::PNGImageFormat{}.writeImageToStream(image, stream));
}

// The whole page, in the smallest window, in the one that is not scaled, and in a large one.
void keepWholePage(SongRig& rig, const juce::String& name)
{
    PageView page{rig.model};
    for (const auto& [width, height] : {std::pair{960, 600}, std::pair{1280, 800}, std::pair{1920, 1200}}) {
        page.setSize(width, height);
        keepToLookAt(page, name + "-" + juce::String(width), 1.0f);
    }
}

// The same while a pattern is being dragged there.
void keepWholePageDragging(SongRig& rig, int keysAndButtons, OrderSlot from, OrderSlot to, const juce::String& name,
                           juce::Point<float> besideMiddle = {9.0f, 3.0f})
{
    for (const auto& [width, height] : {std::pair{960, 600}, std::pair{1280, 800}}) {
        PageView page{rig.model};
        page.setSize(width, height);
        test::HiddenWindow window{page};
        auto& strip = test::find<songs::SongStrip>(page, "Song");
        window.button = juce::ModifierKeys{keysAndButtons};
        window.pressAt(strip, test::pointInStrip(from), 1000);
        window.dragTo(strip, test::pointInStrip(to) + besideMiddle, 1050);
        const auto copies = window.button.isCtrlDown() || window.button.isRightButtonDown();
        CHECK(strip.getComponentAt(test::pointInStrip(to))->getMouseCursor() ==
              (copies ? juce::MouseCursor::CopyingCursor : juce::MouseCursor::DraggingHandCursor));
        keepToLookAt(page, name + "-" + juce::String(width), 1.0f);
        window.dragTo(strip, test::pointInStrip(from), 1100);
        window.releaseAt(strip, test::pointInStrip(from), 1150);
    }
}

std::vector<test::ColumnNumbers> longSong()
{
    std::vector<test::ColumnNumbers> columns;
    for (int place = 0; place < mostOrderEntries; ++place)
        columns.push_back({place / 4 % 100, 100 + place / 2 % 100, 200 + place / 8 % 50, 250 + place % 100});
    return columns;
}

// Rows that come and go, as in a real song.
const std::vector<test::ColumnNumbers> shortSong{{0},          {0, 1},       {0, 1, 2},    {0, 1, 2}, {0, 1, 6, 3},
                                                 {0, 5, 6, 7}, {4, 5, 2, 3}, {4, 1, 2, 8}, {0, 1, 6}, {-1, -1, 6}};

void play(SongRig& rig, int steps)
{
    rig.app.workspace.togglePlay();
    rig.runSteps(steps);
}
} // namespace

TEST_CASE("Shift left drag draws a box in both grids at both window sizes")
{
    for (const auto width : {960, 1280}) {
        SongRig rig(shortSong);
        PageView page{rig.model};
        page.setSize(width, width * 5 / 8);
        test::HiddenWindow window{page};
        window.button = juce::ModifierKeys{juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier};
        auto& strip = test::find<songs::SongStrip>(page, "Song");
        window.pressAt(strip, test::pointInStrip({0, 0}), 1000);
        window.dragTo(strip, test::pointInStrip({4, 2}), 1050);
        keepToLookAt(page, "shift-pattern-" + juce::String(width), 1.0f);
        window.releaseAt(strip, test::pointInStrip({4, 2}), 1100);
        CHECK_FALSE(rig.app.editor.canUndo());

        auto& grid = test::find<GridArea>(page, "Grid");
        const auto end = grid.slotPlaces().slot({3, 6}).getCentre();
        window.pressAt(grid, grid.slotPlaces().slot({0, 0}).getCentre(), 2000);
        window.dragTo(grid, end, 2050);
        CHECK(grid.shownPicture().isBoxBeingDrawn);
        keepToLookAt(page, "shift-note-" + juce::String(width), 1.0f);
        window.releaseAt(grid, end, 2100);
        CHECK_FALSE(rig.app.editor.canUndo());
    }
}

TEST_CASE("plain left drag selects from an empty slot in both grids at both window sizes")
{
    for (const auto width : {960, 1280}) {
        SongRig rig(shortSong);
        REQUIRE(rig.app.workspace.change(setSlot(0, {1, 6}, Note{.pitch = Pitch{60}})));
        PageView page{rig.model};
        page.setSize(width, width * 5 / 8);
        test::HiddenWindow window{page};
        auto& grid = test::find<GridArea>(page, "Grid");
        const auto start = grid.slotPlaces().slot({0, 2}).getCentre();
        const auto end = grid.slotPlaces().slot({1, 6}).getCentre();
        window.pressAt(grid, start, 1000);
        window.dragTo(grid, end, 1050);
        keepToLookAt(page, "select-note-" + juce::String(width), 1.0f);
        window.releaseAt(grid, end, 1100);
        CHECK(rig.app.workspace.selection() == SlotRect::spanning({0, 2}, {1, 6}));
        CHECK(rig.app.workspace.shownSlot({0, 2}) == Slot{Empty{}});
        CHECK(rig.app.workspace.shownSlot({1, 6}) == Slot{Note{.pitch = Pitch{60}}});
        const auto before = rig.order();

        auto& strip = test::find<songs::SongStrip>(page, "Song");
        window.pressAt(strip, test::pointInStrip({0, 1}), 2000);
        window.dragTo(strip, test::pointInStrip({4, 2}), 2050);
        keepToLookAt(page, "select-pattern-" + juce::String(width), 1.0f);
        window.releaseAt(strip, test::pointInStrip({4, 2}), 2100);
        CHECK(rig.order() == before);
    }
}

TEST_CASE("right drag preview on the note grid at both window sizes")
{
    SongRig rig(shortSong);
    for (const auto width : {960, 1280}) {
        PageView page{rig.model};
        page.setSize(width, width * 5 / 8);
        test::HiddenWindow window{page};
        auto& grid = test::find<GridArea>(page, "Grid");
        window.button = juce::ModifierKeys::rightButtonModifier;
        const auto start = grid.slotPlaces().slot({0, 0}).getCentre();
        const auto end = grid.slotPlaces().slot({3, 6}).getCentre();
        window.pressAt(grid, start, 1000);
        window.dragTo(grid, end, 1050);
        CHECK(grid.shownPicture().landsAsCopy);
        keepToLookAt(page, "page-note-right-drag-" + juce::String(width), 1.0f);
        window.releaseAt(grid, start, 1100);
    }
}

TEST_CASE("pictures to check by eye")
{
    const look::AppLookAndFeel appLook;
    juce::LookAndFeel::setDefaultLookAndFeel(const_cast<look::AppLookAndFeel*>(&appLook));

    SUBCASE("a new song")
    {
        SongRig rig;
        keepToLookAt(rig.area, "new-song");
        keepWholePage(rig, "page-new-song");
    }
    SUBCASE("a long song")
    {
        SongRig rig(longSong());
        rig.app.workspace.showPlace(250);
        rig.deliverChanges();
        keepToLookAt(rig.area, "long-song");
    }
    SUBCASE("a selected pattern, and a whole column, while playing")
    {
        SongRig rig(shortSong);
        rig.tap(OrderSlot{4, 3});
        play(rig, 20);
        keepToLookAt(rig.area, "pattern-while-playing");
        rig.app.workspace.setLooping(true);
        keepToLookAt(rig.area, "loop-while-playing");
        rig.tap(4);
        keepToLookAt(rig.area, "column-while-playing");
        keepWholePage(rig, "page-while-playing");
    }
    SUBCASE("a song that repeats two patterns, with one of them selected")
    {
        SongRig rig({{0, 2}, {1, 2}, {0, 2}, {1, 2}, {0, 2}, {1, 2}});
        rig.tap(OrderSlot{2, 0});
        keepWholePage(rig, "page-repeats");
        rig.tap(2);
        keepWholePage(rig, "page-repeats-column");
        rig.tap(OrderSlot{2, 0});
        play(rig, 20);
        keepWholePage(rig, "page-repeats-while-playing");
    }
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
}

// In tests of their own, because all the rigs of one test share the stack in a Debug build.
TEST_CASE("pictures of an empty slot and of a group, to check by eye")
{
    const look::AppLookAndFeel appLook;
    juce::LookAndFeel::setDefaultLookAndFeel(const_cast<look::AppLookAndFeel*>(&appLook));

    SUBCASE("an empty slot that is selected")
    {
        SongRig rig(shortSong);
        rig.tap(OrderSlot{1, 2});
        keepToLookAt(rig.area, "empty-slot");
    }
    SUBCASE("a group")
    {
        SongRig rig(shortSong);
        rig.tap(OrderSlot{4, 3});
        rig.press("Group");
        keepToLookAt(rig.area, "group-asks-for-the-first");
        rig.tap(3);
        keepToLookAt(rig.area, "group-asks-for-the-last");
        rig.tap(5);
        rig.press("Copy group");
        keepToLookAt(rig.area, "group");
        rig.app.workspace.setLooping(true);
        play(rig, 20);
        keepToLookAt(rig.area, "group-loops-while-playing");
    }
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
}

TEST_CASE("pictures of what is being dragged, to check by eye")
{
    const look::AppLookAndFeel appLook;
    juce::LookAndFeel::setDefaultLookAndFeel(const_cast<look::AppLookAndFeel*>(&appLook));

    SUBCASE("a pattern and a column being dragged")
    {
        SongRig rig(shortSong);
        const auto keepDragging = [&](auto from, auto to, const char* name,
                                      juce::Point<float> besideMiddle = {9.0f, 3.0f}) {
            rig.mouse.press(rig.middleOf(from));
            rig.mouse.dragTo(rig.middleOf(to) + besideMiddle);
            keepToLookAt(rig.area, name);
            rig.mouse.dragTo(rig.middleOf(from));
            rig.mouse.release();
        };
        keepDragging(OrderSlot{4, 3}, OrderSlot{2, 3}, "dragging-onto-an-empty-slot");
        keepDragging(OrderSlot{4, 3}, OrderSlot{6, 1}, "dragging-onto-a-pattern");
        keepDragging(1, 4, "dragging-a-column");
        rig.mouse.held = juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::ctrlModifier;
        keepDragging(OrderSlot{4, 3}, OrderSlot{2, 3}, "copying-onto-an-empty-slot");
        keepDragging(OrderSlot{4, 3}, OrderSlot{6, 1}, "copying-onto-a-pattern");
        keepDragging(OrderSlot{4, 3}, OrderSlot{6, 1}, "copying-between-two-columns", {-16.0f, 3.0f});
        keepDragging(OrderSlot{4, 3}, OrderSlot{0, 2}, "copying-before-the-first-column", {-16.0f, 3.0f});
    }
    SUBCASE("a pattern being dragged on the whole page")
    {
        SongRig rig(shortSong);
        rig.tap(OrderSlot{4, 3});
        constexpr int left = juce::ModifierKeys::leftButtonModifier, ctrl = juce::ModifierKeys::ctrlModifier;
        keepWholePageDragging(rig, left | ctrl, {4, 3}, {2, 3}, "page-copying-onto-an-empty-slot");
        keepWholePageDragging(rig, left | ctrl, {4, 3}, {6, 1}, "page-copying-onto-a-pattern");
        keepWholePageDragging(rig, left | ctrl, {4, 3}, {10, 2}, "page-copying-behind-the-last-column");
        keepWholePageDragging(rig, left | ctrl, {4, 3}, {6, 1}, "page-copying-between-two-columns", {-16.0f, 3.0f});
        keepWholePageDragging(rig, left | ctrl, {4, 3}, {6, 1}, "page-copying-exactly-onto-a-pattern", {});
        keepWholePageDragging(rig, juce::ModifierKeys::rightButtonModifier, {4, 3}, {2, 1}, "page-right-drag");
        keepWholePageDragging(rig, left, {4, 3}, {2, 3}, "page-moving");
        keepWholePageDragging(rig, left, {4, 3}, {6, 1}, "page-swapping");
    }
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
}

// The best round counts, because other programs can slow down the rest. The computers at GitHub differ too much for a
// limit.
TEST_CASE("the strip stays quick with 500 columns while playing")
{
    using Clock = std::chrono::steady_clock;
    const auto milliseconds = [](Clock::duration time) {
        return std::chrono::duration<double, std::milli>(time).count();
    };
    constexpr double oneScreenRefresh = 1000.0 / 60.0;
    constexpr int rounds = 4, steps = rounds * stepCount;
    constexpr float scale = 2.0f; // A sharp screen, or a 4K window

    SongRig rig(longSong());
    juce::Image image{juce::Image::RGB, rig.area.getWidth() * 2, rig.area.getHeight() * 2, true};
    juce::Graphics g{image};
    g.addTransform(juce::AffineTransform::scale(scale));
    rig.app.workspace.togglePlay();

    const auto firstStart = Clock::now();
    rig.area.paintEntireComponent(g, true); // Loads the fonts too, once for each start of the app.
    const auto first = Clock::now() - firstStart;

    // Draws the whole area each time. The app draws less: only the boxes that changed.
    Clock::duration updating{}, drawing{}, slowest{}, bestRound = Clock::duration::max();
    for (int round = 0; round < rounds; ++round) {
        const auto drawnBefore = drawing;
        for (int step = 0; step < stepCount; ++step) {
            const auto start = Clock::now();
            rig.runSteps(1); // Makes the sound too, and tells the strip.
            const auto updated = Clock::now();
            rig.area.paintEntireComponent(g, true);
            const auto drawn = Clock::now();
            updating += updated - start;
            drawing += drawn - updated;
            slowest = std::max(slowest, drawn - updated);
        }
        bestRound = std::min(bestRound, drawing - drawnBefore);
    }
    const double best = milliseconds(bestRound) / stepCount;
    const auto editStart = Clock::now();
    rig.press("Delete");
    rig.undo();
    const auto edited = Clock::now() - editStart;

    MESSAGE("500 columns, average of ", steps, " steps: ", milliseconds(updating) / steps,
            " ms to make one step of sound and update, ", milliseconds(drawing) / steps,
            " ms to draw the whole area, in the best round ", best, " ms, slowest ", milliseconds(slowest),
            " ms. The first time: ", milliseconds(first), " ms. Delete and undo together: ", milliseconds(edited),
            " ms");
    if (test::isAtGitHub())
        std::cout << "Found out: 500 columns take " << best << " ms to draw, with no limit here" << std::endl;
    else
        CHECK(best < oneScreenRefresh);
}

TEST_CASE("mouse clicks clone or repeat a pattern and copy a note at both window sizes")
{
    using Mods = juce::ModifierKeys;
    constexpr int noteButtons[]{
        Mods::rightButtonModifier,
#if JUCE_MAC
        Mods::leftButtonModifier | Mods::ctrlModifier,
#endif
        Mods::middleButtonModifier,
    };
    for (const auto width : {960, 1280})
        for (const int button : noteButtons) {
            CAPTURE(width);
            CAPTURE(button);
            const bool clone = button != Mods::rightButtonModifier;
            SongRig rig(shortSong);
            PageView page{rig.model};
            page.setSize(width, width * 5 / 8);
            test::HiddenWindow window{page};
            auto& strip = test::find<songs::SongStrip>(page, "Song");
            window.clickAt(strip, test::pointInStrip({0, 0}), 1000);
            window.button = clone ? Mods::middleButtonModifier : Mods::rightButtonModifier;
            const auto target = test::pointInStrip({1, 1});
            if (!clone) {
                window.pressAt(strip, target, 1800);
                REQUIRE(rig.app.editor.song().order[1].at(1));
                window.releaseAt(strip, target, 1900);
                CHECK_FALSE(rig.app.editor.song().order[1].at(1));
                keepToLookAt(page, "cleared-pattern-" + juce::String(width), 1.0f);
            }
            window.clickAt(strip, target, 2000);
            const auto& song = rig.app.editor.song();
            const auto& order = song.order;
            REQUIRE(order[0].at(0));
            REQUIRE(order[1].at(1));
            CHECK((order[1].at(1) != order[0].at(0)) == clone);
            const auto* original = song.findPattern(*order[0].at(0));
            const auto* placed = song.findPattern(*order[1].at(1));
            REQUIRE(original);
            REQUIRE(placed);
            CHECK(placed->slots == original->slots);
            auto& grid = test::find<GridArea>(page, "Grid");
            window.button = Mods::leftButtonModifier;
            window.clickAt(grid, grid.slotPlaces().slot({0, 0}).getCentre(), 3000);
            window.button = button;
            const auto note = grid.slotPlaces().slot({3, 6}).getCentre();
            if (!clone) {
                auto& workspace = rig.app.workspace;
                REQUIRE(workspace.change(setSlot(workspace.shownPlace(), {3, 6}, Note{.pitch = Pitch{72}})));
                window.pressAt(grid, note, 3800);
                REQUIRE(std::holds_alternative<Note>(workspace.shownSlot({3, 6})));
                window.releaseAt(grid, note, 3900);
                CHECK(std::holds_alternative<Empty>(workspace.shownSlot({3, 6})));
                keepToLookAt(page, "cleared-note-" + juce::String(width), 1.0f);
            }
            const auto source = rig.app.workspace.shownSlot({0, 0});
            REQUIRE(std::holds_alternative<Note>(source));
            window.clickAt(grid, note, 4000);
            CHECK(rig.app.workspace.shownSlot({0, 0}) == source);
            CHECK(rig.app.workspace.shownSlot({3, 6}) == rig.app.workspace.shownSlot({0, 0}));
            keepToLookAt(page, (clone ? "clone-" : "right-click-") + juce::String(width), 1.0f);
        }
}

TEST_CASE("a sideways second press previews a row of repeats and a row of notes at both window sizes")
{
    for (const auto width : {960, 1280}) {
        SongRig rig(std::vector<test::ColumnNumbers>{{0}, {1}, {2}, {3}, {4}, {5}});
        PageView page{rig.model};
        page.setSize(width, width * 5 / 8);
        test::HiddenWindow window{page};
        auto& strip = test::find<songs::SongStrip>(page, "Song");
        const auto source = test::pointInStrip({4, 0});
        const auto end = test::pointInStrip({0, 0});
        window.clickAt(strip, source, 1000);
        window.clickAt(strip, source, 2000);
        window.pressAt(strip, source, 2100);
        window.dragTo(strip, end, 2200);
        keepToLookAt(page, "paint-patterns-" + juce::String(width), 1.0f);
        window.releaseAt(strip, end, 2300);
        const auto& order = rig.app.editor.song().order;
        for (int place = 0; place < 4; ++place)
            CHECK(order[static_cast<size_t>(place)].at(0) == order[4].at(0));

        auto& grid = test::find<GridArea>(page, "Grid");
        const auto start = grid.slotPlaces().slot({0, 0}).getCentre();
        const auto finish = grid.slotPlaces().slot({0, 6}).getCentre();
        window.clickAt(grid, start, 3000);
        window.clickAt(grid, start, 4000);
        window.pressAt(grid, start, 4100);
        window.dragTo(grid, finish, 4200);
        keepToLookAt(page, "paint-notes-" + juce::String(width), 1.0f);
        window.releaseAt(grid, finish, 4300);
        for (int step = 1; step <= 6; ++step)
            CHECK(rig.app.workspace.shownSlot({0, step}) == rig.app.workspace.shownSlot({0, 0}));

        const Note unselected{.pitch = Pitch{72}};
        REQUIRE(rig.app.workspace.change(setSlot(rig.app.workspace.shownPlace(), {0, 1}, unselected)));
        const auto before = rig.app.workspace.shownSlots();
        auto painted = before;
        for (int step = 1; step <= 5; ++step)
            painted.at({0, step}) = unselected;

        const auto firstNote = grid.slotPlaces().slot({0, 1}).getCentre();
        const auto lastNote = grid.slotPlaces().slot({0, 5}).getCentre();
        window.clickAt(grid, firstNote, 5000);
        window.pressAt(grid, firstNote, 5100);
        window.dragTo(grid, lastNote, 5200);
        CHECK(grid.shownPicture().slots == painted);
        CHECK(rig.app.workspace.shownSlots() == before);
        keepToLookAt(page, "paint-unselected-note-" + juce::String(width), 1.0f);
        window.releaseAt(grid, lastNote, 5300);
        CHECK(rig.app.workspace.shownSlots() == painted);

        const auto firstPattern = test::pointInStrip({1, 0});
        const auto lastPattern = test::pointInStrip({3, 0});
        window.clickAt(strip, firstPattern, 6000);
        window.pressAt(strip, firstPattern, 6100);
        window.dragTo(strip, lastPattern, 6200);
        keepToLookAt(page, "erase-patterns-" + juce::String(width), 1.0f);
        window.releaseAt(strip, lastPattern, 6300);
        CHECK(rig.order() == "04 04 05");
    }
}

TEST_CASE("a sideways second press sweeps the original box in both grids at both window sizes")
{
    for (const auto width : {960, 1280}) {
        SongRig rig(std::vector<test::ColumnNumbers>{{0, 1}, {2, 3}, {4, 5}, {6, 7}, {8, 9}});
        REQUIRE(rig.app.workspace.change(setSlot(0, {0, 1}, Stop{})));
        REQUIRE(rig.app.workspace.change(setSlot(0, {1, 5}, Stop{})));
        PageView page{rig.model};
        page.setSize(width, width * 5 / 8);
        test::HiddenWindow window{page};
        const auto sweep = [&](juce::Component& area, auto start, auto corner, auto end, juce::String name) {
            window.changeKeys(juce::ModifierKeys::shiftModifier);
            window.pressAt(area, start, 1000);
            window.dragTo(area, corner, 1100);
            window.releaseAt(area, corner, 1200);
            window.changeKeys(0);
            window.clickAt(area, start, 2000);
            window.pressAt(area, start, 2100);
            window.dragTo(area, end, 2200);
            keepToLookAt(page, name + juce::String(width), 1.0f);
            window.releaseAt(area, end, 2300);
        };
        auto& grid = test::find<GridArea>(page, "Grid");
        const auto centre = [&](SlotPosition slot) { return grid.slotPlaces().slot(slot).getCentre(); };
        sweep(grid, centre({0, 1}), centre({1, 2}), centre({0, 4}), "box-notes-");
        CHECK(rig.app.workspace.shownSlot({1, 5}) == Slot{Empty{}});
        auto& strip = test::find<songs::SongStrip>(page, "Song");
        sweep(strip, test::pointInStrip({1, 0}), test::pointInStrip({2, 1}), test::pointInStrip({3, 0}),
              "box-patterns-");
        CHECK(rig.order() == "00/01");
    }
}

TEST_CASE("separate green selections remain visible together at 1280 by 800")
{
    SongRig rig(shortSong);
    PageView page{rig.model};
    page.setSize(1280, 800);
    test::HiddenWindow window{page};
    using Mods = juce::ModifierKeys;
    auto& strip = test::find<songs::SongStrip>(page, "Song");
    auto& grid = test::find<GridArea>(page, "Grid");
    int time = 1000;
    const auto box = [&](juce::Component& component, auto from, auto to, bool add) {
        window.button = Mods{Mods::leftButtonModifier | Mods::shiftModifier | (add ? Mods::commandModifier : 0)};
        window.pressAt(component, from, time);
        window.dragTo(component, to, time + 50);
        window.releaseAt(component, to, time + 100);
        rig.deliverChanges();
        time += 1000;
    };
    box(strip, test::pointInStrip({1, 0}), test::pointInStrip({3, 1}), false);
    box(strip, test::pointInStrip({6, 1}), test::pointInStrip({8, 2}), true);
    const auto centre = [&](SlotPosition slot) { return grid.slotPlaces().slot(slot).getCentre(); };
    box(grid, centre({2, 3}), centre({4, 7}), false);
    box(grid, centre({6, 12}), centre({9, 16}), true);
    box(grid, centre({9, 17}), centre({9, 20}), true);
    box(grid, centre({11, 24}), centre({13, 27}), true);
    CHECK(rig.app.workspace.selectedCells().contains(3, 2));
    CHECK_FALSE(rig.app.workspace.selectedCells().contains(10, 5));
    CHECK(rig.app.workspace.selectedCells().contains(27, 13));
    keepToLookAt(page, "separate-selections-1280", 1.0f);
}
