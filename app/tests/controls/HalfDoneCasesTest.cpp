// What happens when something else happens while Clone or Select waits.

#include "../grid/HiddenWindow.h"
#include "Rig.h"

#include "grid/GridArea.h"
#include "songs/SongsArea.h"

#include <doctest/doctest.h>

#include <chrono>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;
using Source = juce::MouseInputSource::InputSourceType;

namespace {

const Note note{.pitch = Pitch{60}};
constexpr SlotRect oldSelection{.track = 5, .step = 12, .tracks = 2, .steps = 3};
constexpr SlotPosition firstCorner{5, 12};

struct Button {
    std::string name;
    void (Workspace::*press)();
    bool (Workspace::*isOn)() const;
};
const Button cloneButton{"Clone", &Workspace::pressClone, &Workspace::isCloning};
const Button selectButton{"Select", &Workspace::pressSelect, &Workspace::isSelecting};
const std::vector buttons{cloneButton, selectButton};

/// The grid and the pattern grid together, in a window that JUCE takes for a real one.
struct HalfDonePage : Rig {
    HalfDonePage()
    {
        const auto areas = layout::areaBounds();
        root.setSize(layout::pageWidth, layout::pageHeight);
        grid.setBounds(areas.grid);
        songs.setBounds(areas.songs);
        root.addAndMakeVisible(grid);
        root.addAndMakeVisible(songs);
        window = std::make_unique<HiddenWindow>(root);
        window->button = juce::ModifierKeys{juce::ModifierKeys::leftButtonModifier};
        window->clickAt(root, {1.0f, 1.0f}, 1, Source::pen); // The first event of a new source can be lost.
    }

    songs::SongStrip& strip() { return test::find<songs::SongStrip>(songs, "Song"); }

    juce::Point<float> centreOf(SlotPosition slot) const
    {
        return grid.slotPlaces().slot(slot).getCentre();
    }

    static juce::Point<float> slotPoint(OrderSlot slot)
    {
        constexpr int besideNames = 23;
        const juce::Point<int> corner{besideNames + slot.place * songs::ColumnBox::width,
                                      songs::NumberBox::height + slot.row * songs::SlotBox::height};
        return corner.translated(songs::SlotBox::width / 2, songs::SlotBox::height / 2).toFloat();
    }

    static juce::Point<float> numberPoint(int place)
    {
        constexpr int besideNames = 23;
        return {static_cast<float>(besideNames + place * songs::ColumnBox::width + songs::ColumnBox::width / 2),
                static_cast<float>(songs::NumberBox::height / 2)};
    }

    void tapStrip(int place, std::optional<int> row, Source source = Source::mouse)
    {
        window->clickAt(strip(), row ? slotPoint({place, *row}) : numberPoint(place), moment += 2000, source);
        deliverChanges();
    }

    struct Before {
        std::shared_ptr<const Song> song;
        std::optional<std::size_t> undoStep;
        bool canRedo = false;
        SlotRect selection;
        SlotPosition cursor;
        int shownPlace = 0;
        std::optional<PlaceRange> group;
        bool isPlaying = false;
    };

    Before before() const
    {
        const auto& workspace = app.workspace;
        return {.song = app.editor.snapshot(),
                .undoStep = app.editor.undoStepNumber(),
                .canRedo = app.editor.canRedo(),
                .selection = workspace.selection(),
                .cursor = workspace.cursor(),
                .shownPlace = workspace.shownPlace(),
                .group = workspace.group(),
                .isPlaying = workspace.isPlaying()};
    }

    void checkUnchanged(const Before& before, bool withGroup = true, bool withShown = true) const
    {
        const auto& workspace = app.workspace;
        CHECK(*app.editor.snapshot() == *before.song);
        CHECK(app.editor.undoStepNumber() == before.undoStep);
        CHECK(app.editor.canRedo() == before.canRedo);
        CHECK(workspace.selection() == before.selection);
        CHECK(workspace.cursor() == before.cursor);
        if (withShown)
            CHECK(workspace.shownPlace() == before.shownPlace);
        if (withGroup)
            CHECK(workspace.group() == before.group);
    }

    GridArea grid{app};
    SongsArea songs{app};
    juce::Component root;
    std::shared_ptr<HiddenWindow> window;
    juce::int64 moment = 10000;
};

void begin(HalfDonePage& page, const Button& button)
{
    (page.app.workspace.*button.press)();
    REQUIRE((page.app.workspace.*button.isOn)());
}

} // namespace

TEST_CASE("a key that comes while Clone or Select waits is not written after it ends")
{
    for (const auto& button : buttons)
        for (const bool isPlaying : {false, true}) {
            CAPTURE(button.name);
            CAPTURE(isPlaying);
            HalfDonePage page;
            auto& workspace = page.app.workspace;
            page.put(0, 0, note);
            workspace.select(SlotRect::single({0, 0}));
            if (isPlaying) {
                workspace.togglePlay();
                page.runSteps(1);
            }
            page.clock = LiveEngine::Clock::time_point{std::chrono::milliseconds{1000}};
            const Press firstKey = workspace.pressKey(Pitch{48});
            REQUIRE(firstKey != Press::none);
            const auto before = page.before();
            begin(page, button);
            page.clock += std::chrono::milliseconds{51}; // Just over the chord's 50 ms.
            const Press waiting = workspace.pressKey(Pitch{52});
            REQUIRE(waiting != Press::none);
            REQUIRE(workspace.hasWaitingKeys());
            CHECK(page.grid.keyPressed(juce::KeyPress{juce::KeyPress::escapeKey}, &page.grid));
            CHECK_FALSE(workspace.isHalfDone());
            page.clock += std::chrono::milliseconds{200};
            HalfDonePage::waitForTimers();
            page.checkUnchanged(before);
            CHECK_FALSE(workspace.hasWaitingKeys());
            CHECK(workspace.isPlaying() == isPlaying);
            workspace.letGo(firstKey);
            workspace.letGo(waiting);
            HalfDonePage::waitForTimers(20);
            page.checkUnchanged(before);
        }
}

TEST_CASE("a tap on another row of the same column ends Clone or Select although the cursor is there already")
{
    for (const auto& button : buttons)
        for (const bool isPlaying : {false, true}) {
            CAPTURE(button.name);
            CAPTURE(isPlaying);
            HalfDonePage page;
            auto& workspace = page.app.workspace;
            page.openTwoColumns();
            workspace.goToSlot({0, 0});
            page.put(4, 6, note);
            workspace.select(SlotRect::single({4, 6}));
            REQUIRE(workspace.selectedRow() == 0);
            if (isPlaying) {
                workspace.togglePlay();
                page.runSteps(1);
            }
            const auto before = page.before();
            begin(page, button);
            page.tapStrip(0, 1);
            CHECK_FALSE(workspace.isHalfDone());
            CHECK_FALSE(workspace.isDragging());
            CHECK(workspace.selectedRow() == 1);
            page.checkUnchanged(before);
            CHECK(workspace.isPlaying() == isPlaying);
        }
}

TEST_CASE("a second finger on another column ends a Clone placement that is held")
{
    for (const bool isPlaying : {false, true}) {
        CAPTURE(isPlaying);
        HalfDonePage page;
        auto& workspace = page.app.workspace;
        page.openTwoColumns();
        page.put(2, 6, note);
        workspace.select(SlotRect::single({2, 6}));
        if (isPlaying) {
            workspace.togglePlay();
            page.runSteps(1);
        }
        const auto before = page.before();
        begin(page, cloneButton);
        page.window->pressAt(page.grid, page.centreOf({8, 17}), page.moment += 2000, Source::mouse);
        CHECK(workspace.isGridHeld());
        CHECK(workspace.isCloning());
        page.window->clickAt(page.strip(), HalfDonePage::numberPoint(1), page.moment += 100, Source::pen);
        page.deliverChanges();
        CHECK_FALSE(workspace.isHalfDone());
        CHECK_FALSE(workspace.isCloning());
        CHECK_FALSE(workspace.isGridHeld());
        CHECK(workspace.shownPlace() == 1);
        page.window->releaseAt(page.grid, page.centreOf({8, 17}), page.moment += 100, Source::mouse);
        page.deliverChanges();
        page.checkUnchanged(before, true, false);
        CHECK_FALSE(workspace.isHalfDone());
        CHECK(workspace.shownPlace() == 1);
        CHECK(workspace.isPlaying() == isPlaying);
    }
}

TEST_CASE("a second finger on a track label does not take the Select corner from the first finger")
{
    for (const bool isPlaying : {false, true}) {
        CAPTURE(isPlaying);
        HalfDonePage page;
        auto& workspace = page.app.workspace;
        workspace.select(oldSelection);
        if (isPlaying) {
            workspace.togglePlay();
            page.runSteps(1);
        }
        const auto before = page.before();
        workspace.pressSelect();
        REQUIRE(workspace.isSelecting());
        page.window->pressAt(page.grid, page.centreOf({8, 20}), page.moment += 2000, Source::mouse);
        REQUIRE(workspace.openSelection()->to == SlotPosition{8, 20});
        const auto label = page.grid.slotPlaces().trackLabel(3).getCentre().toFloat();
        page.window->pressAt(page.grid, label, page.moment += 100, Source::pen);
        page.window->releaseAt(page.grid, label, page.moment += 50, Source::pen);
        page.deliverChanges();
        CHECK(workspace.isSelecting());
        CHECK(workspace.selection() == oldSelection);
        page.window->dragTo(page.grid, page.centreOf({2, 17}), page.moment += 100, Source::mouse);
        CHECK(workspace.openSelection()->to == SlotPosition{2, 17});
        page.window->releaseAt(page.grid, page.centreOf({2, 17}), page.moment += 100, Source::mouse);
        page.deliverChanges();
        REQUIRE(workspace.isSelecting());
        CHECK(workspace.openSelection()->to == SlotPosition{2, 17});
        workspace.pressSelect();
        const SlotRect expected = SlotRect::spanning(firstCorner, {2, 17});
        CHECK_FALSE(workspace.isSelecting());
        CHECK(workspace.selection() == expected);
        CHECK(workspace.cursor() == SlotPosition{expected.track, expected.step});
        CHECK(*page.app.editor.snapshot() == *before.song);
        CHECK(page.app.editor.undoStepNumber() == before.undoStep);
        CHECK(workspace.isPlaying() == isPlaying);
    }
}

TEST_CASE("GROUP and tapping the ends of a group end Clone or Select before the group and loop change")
{
    for (const auto& button : buttons)
        for (const bool isPlaying : {false, true}) {
            CAPTURE(button.name);
            CAPTURE(isPlaying);
            HalfDonePage page;
            auto& workspace = page.app.workspace;
            page.openTwoColumns();
            page.put(2, 6, note);
            workspace.select(SlotRect::single({2, 6}));
            workspace.setLooping(true);
            auto& groupButton = test::find<juce::Button>(page.songs, "Group");
            groupButton.onClick();
            REQUIRE(groupButton.getButtonText().contains("first"));
            if (isPlaying) {
                workspace.togglePlay();
                page.runSteps(1);
            }
            const auto before = page.before();
            const auto loopBefore = workspace.loopedPlaces();
            begin(page, button);
            page.tapStrip(0, std::nullopt);
            CHECK_FALSE(workspace.isHalfDone());
            CHECK_FALSE((workspace.*button.isOn)());
            CHECK_FALSE(workspace.group().has_value());
            CHECK(workspace.loopedPlaces() == loopBefore);
            page.checkUnchanged(before);
            page.tapStrip(1, std::nullopt);
            CHECK_FALSE(workspace.isHalfDone());
            CHECK(workspace.group() == PlaceRange{0, 1});
            CHECK(workspace.loopedPlaces() == PlaceRange{0, 1});
            page.checkUnchanged(before, false);
            CHECK(workspace.isPlaying() == isPlaying);

            workspace.setGroup(std::nullopt);
            const auto beforeGroup = page.before();
            const auto loopBeforeGroup = workspace.loopedPlaces();
            begin(page, button);
            groupButton.onClick();
            CHECK_FALSE(workspace.isHalfDone());
            CHECK_FALSE(workspace.group().has_value());
            CHECK(workspace.loopedPlaces() == loopBeforeGroup);
            page.checkUnchanged(beforeGroup);
        }
}

TEST_CASE("a press on the other control ends Clone or Select also when it has nothing to do")
{
    for (const bool isPlaying : {false, true})
        for (const Slot& selected : {Slot{Empty{}}, Slot{PatternBreak{}}, Slot{Stop{}}, Slot{note}}) {
            CAPTURE(isPlaying);
            CAPTURE(selected.index());
            HalfDonePage page;
            auto& workspace = page.app.workspace;
            page.put(3, 3, selected);
            workspace.select(SlotRect::single({3, 3}));
            if (isPlaying) {
                workspace.togglePlay();
                page.runSteps(1);
            }
            const auto before = page.before();
            const bool canClone = workspace.canClone();
            REQUIRE(canClone == (std::holds_alternative<Stop>(selected) || std::holds_alternative<Note>(selected)));
            workspace.pressSelect();
            REQUIRE(workspace.isSelecting());
            workspace.pressClone();
            CHECK_FALSE(workspace.isSelecting());
            if (canClone) {
                CHECK(workspace.isCloning());
                workspace.cancelHalfDone();
            } else {
                CHECK_FALSE(workspace.isHalfDone());
            }
            page.checkUnchanged(before);
            CHECK(workspace.isPlaying() == isPlaying);
        }

    for (const bool isPlaying : {false, true})
        for (const Slot& selected : {Slot{Stop{}}, Slot{note}}) {
            CAPTURE(isPlaying);
            CAPTURE(selected.index());
            HalfDonePage page;
            auto& workspace = page.app.workspace;
            page.put(3, 3, selected);
            workspace.select(SlotRect::single({3, 3}));
            if (isPlaying) {
                workspace.togglePlay();
                page.runSteps(1);
            }
            const auto before = page.before();
            workspace.pressClone();
            REQUIRE(workspace.isCloning());
            workspace.pressSelect();
            CHECK_FALSE(workspace.isCloning());
            CHECK(workspace.isSelecting());
            page.checkUnchanged(before);
            workspace.cancelHalfDone();
            page.checkUnchanged(before);
            CHECK(workspace.isPlaying() == isPlaying);
        }
}

TEST_CASE("a press on Clone or Select ends a gesture held by a finger on the grid, and an ordinary drag stays as it is")
{
    for (const auto& held : buttons)
        for (const auto& pressed : buttons)
            for (const bool isPlaying : {false, true}) {
                CAPTURE(held.name);
                CAPTURE(pressed.name);
                CAPTURE(isPlaying);
                HalfDonePage page;
                auto& workspace = page.app.workspace;
                page.put(2, 6, note);
                workspace.select(SlotRect::single({2, 6}));
                if (isPlaying) {
                    workspace.togglePlay();
                    page.runSteps(1);
                }
                const auto before = page.before();
                begin(page, held);
                page.window->pressAt(page.grid, page.centreOf({8, 17}), page.moment += 2000, Source::mouse);
                REQUIRE(workspace.isGridHeld());
                (workspace.*pressed.press)();
                CHECK_FALSE(workspace.isHalfDone());
                CHECK_FALSE(workspace.isDragging());
                CHECK_FALSE(workspace.isGridHeld());
                page.checkUnchanged(before);
                page.window->releaseAt(page.grid, page.centreOf({8, 17}), page.moment += 100, Source::mouse);
                page.deliverChanges();
                page.checkUnchanged(before);
                CHECK_FALSE(workspace.isHalfDone());
                CHECK(workspace.isPlaying() == isPlaying);
            }

    for (const bool isPlaying : {false, true}) {
        CAPTURE(isPlaying);
        HalfDonePage page;
        auto& workspace = page.app.workspace;
        page.put(2, 6, note);
        workspace.select(SlotRect::single({2, 6}));
        if (isPlaying) {
            workspace.togglePlay();
            page.runSteps(1);
        }
        page.window->pressAt(page.grid, page.centreOf({2, 6}), page.moment += 2000, Source::mouse);
        page.window->dragTo(page.grid, page.centreOf({8, 17}), page.moment += 100, Source::mouse);
        REQUIRE(workspace.isGridHeld());
        workspace.pressClone();
        workspace.pressSelect();
        CHECK_FALSE(workspace.isHalfDone());
        CHECK(workspace.isGridHeld());
        page.window->releaseAt(page.grid, page.centreOf({8, 17}), page.moment += 100, Source::mouse);
        page.deliverChanges();
        CHECK_FALSE(workspace.isHalfDone());
        CHECK(workspace.shownSlots().at({2, 6}) == Slot{Empty{}});
        CHECK(workspace.shownSlots().at({8, 17}) == Slot{note});
        CHECK(workspace.isPlaying() == isPlaying);
    }
}
