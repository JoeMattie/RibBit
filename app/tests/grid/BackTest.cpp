#include "TestGrid.h"
#include "../controls/Rig.h"
#include "grid/AutomationGraph.h"
#include "core/edit/AutomationCommands.h"
#include "core/edit/SongCommands.h"

#include <doctest/doctest.h>

using namespace iconsequence;
using Mods = juce::ModifierKeys;

namespace {
const AutomationNote dull{.changes = {{"instrument.1.cutoff", 400.0}}};
constexpr SlotPosition filled{5, 8}, empty{5, 12};

// A pattern with many notes, turned over, with one automation note.
struct BackGrid : test::TestGrid {
    BackGrid()
    {
        openBusyPattern();
        REQUIRE(context.editor.apply(setAutomationNote(context.workspace.shownPlace(), filled, dull)).ok());
        settle();
        context.workspace.showSide(PatternSide::automation);
        front = slots();
    }
    Automation back() const { return context.workspace.shownAutomation(); }

    SlotGrid front;
};
} // namespace

TEST_CASE("on the back, a double-click on an empty slot places an automation note, in one undo step")
{
    BackGrid t;
    t.pressTwice(empty);
    CHECK(t.back().size() == 1);
    t.finger.release();
    CHECK(t.back() == Automation{{filled, dull}, {empty, {}}});
    CHECK(t.slots() == t.front);
    CHECK(t.context.workspace.cursor() == empty);
    t.context.workspace.undo();
    CHECK(t.back().size() == 1);
}

TEST_CASE("on the back, the pointer moves, copies and erases automation notes, and the notes stay")
{
    struct Case {
        const char* what;
        void (*act)(BackGrid&);
        Automation after;
    };
    const std::vector<Case> cases{
        {"a tap", [](BackGrid& t) { t.tap(filled); }, {{filled, dull}}},
        {"a drag", [](BackGrid& t) { t.drag(filled, {6, 10}); }, {{{6, 10}, dull}}},
        {"a drag after a click",
         [](BackGrid& t) {
             t.pressTwice(filled);
             t.finger.dragTo(t.centreOf({6, 10}));
             t.finger.release();
         },
         {{filled, dull}, {{6, 10}, dull}}},
        {"a drag with the wheel pressed",
         [](BackGrid& t) {
             t.pressMiddle(filled);
             t.finger.dragTo(t.centreOf({6, 10}));
             t.finger.release();
         },
         {{filled, dull}, {{6, 10}, dull}}},
        {"a right click on it",
         [](BackGrid& t) {
             t.pressRight(filled);
             t.finger.release();
         },
         {}},
        {"a right click elsewhere",
         [](BackGrid& t) {
             t.tap(filled);
             t.pressRight(empty);
             t.finger.release();
         },
         {{filled, dull}, {empty, dull}}},
        {"the right button to the right",
         [](BackGrid& t) {
             t.pressRight(filled);
             t.finger.dragTo(t.centreOf({5, 11}));
             t.finger.release();
         },
         {}},
        {"the right button downwards",
         [](BackGrid& t) {
             t.pressRight(filled);
             t.finger.dragTo(t.centreOf({7, 8}));
             t.finger.release();
         },
         {{filled, dull}, {{7, 8}, dull}}},
        {"the wheel",
         [](BackGrid& t) {
             juce::MouseWheelDetails up{};
             up.deltaY = 60.0f / 256.0f; // One notch on Windows. On a Mac, any movement is one.
             t.finger.turnWheel(t.centreOf(filled), up);
         },
         {{filled, dull}}},
    };
    for (const auto& each : cases) {
        CAPTURE(each.what);
        BackGrid t;
        t.put(filled, Note{}); // On the front, all of these would do something to it.
        const auto front = t.slots();
        each.act(t);
        CHECK(t.back() == each.after);
        CHECK(t.slots() == front);
        CHECK_FALSE(t.context.workspace.isDragging());
    }
}

TEST_CASE("a drag on the back shows what the release will do")
{
    BackGrid t;
    t.finger.press(t.centreOf(filled));
    t.finger.dragTo(t.centreOf({6, 10}));
    CHECK(t.grid.shownPicture().back == Automation{{{6, 10}, dull}});
    CHECK(t.grid.shownPicture().slots == t.front);
    CHECK(t.back() == Automation{{filled, dull}});
    t.finger.release();
    CHECK(t.back() == Automation{{{6, 10}, dull}});
}

TEST_CASE("a press ends when the pattern is turned over")
{
    BackGrid t;
    t.context.workspace.putAutomationNote(empty);
    t.finger.press(t.centreOf(filled));
    t.context.workspace.showSide(PatternSide::notes);
    CHECK(t.context.workspace.side() == PatternSide::automation); // Not by a button, while the grid is held.
    t.finger.release();

    t.context.workspace.showSide(PatternSide::notes);
    t.put({2, 2}, Note{});
    t.finger.press(t.centreOf({2, 2}));
    t.finger.dragTo(t.centreOf({3, 3}));
    t.context.workspace.undo(); // The note.
    t.context.workspace.undo(); // The automation note, on the other side.
    REQUIRE(t.context.workspace.side() == PatternSide::automation);
    CHECK_FALSE(t.context.workspace.isDragging());
    const auto back = t.back();
    t.finger.release();
    CHECK(t.back() == back);
}

TEST_CASE("the first click on one side and the second on the other are not a double-click")
{
    BackGrid t;
    t.context.workspace.showSide(PatternSide::notes);
    t.put(empty, Empty{});
    t.tap(empty);
    t.context.workspace.showSide(PatternSide::automation);
    t.finger.press(t.centreOf(empty), 200);
    t.finger.release();
    CHECK(t.back().size() == 1);
}

TEST_CASE("the tooltip on the back says what an automation note changes")
{
    BackGrid t;
    CHECK(t.grid.tooltipAt(t.centreOf(filled)) == "Instrument 1, Cutoff: 400 Hz");
    CHECK(t.grid.tooltipAt(t.centreOf(empty)).isEmpty());
    t.context.workspace.putAutomationNote(empty);
    CHECK(t.grid.tooltipAt(t.centreOf(empty)) == "Changes nothing yet");

    // The song has Sync off, and this note switches it on for its Gap.
    const AutomationNote inTime{
        .changes = {{"effect.2.reverb.gap_steps", 1.5}, {"effect.2.reverb.gap_sync", std::string{"on"}}}};
    REQUIRE(t.context.editor.apply(setEffect(1, Reverb{})).ok());
    REQUIRE(t.context.editor.apply(setAutomationNote(t.context.workspace.shownPlace(), empty, inTime)).ok());
    CHECK(t.grid.tooltipAt(t.centreOf(empty)) == "FX 2 Reverb, Gap: 1.5 steps\nFX 2 Reverb, Gap sync: On");
    t.context.workspace.showSide(PatternSide::notes);
    CHECK(t.grid.tooltipAt(t.centreOf(filled)).isEmpty());
}

TEST_CASE("only the slots that change on the back are drawn again, and all of them when the pattern is turned over")
{
    const grid::GridLayout places{layout::areaBounds().grid.withZeroOrigin()};
    BackGrid t;
    auto before = t.grid.shownPicture();
    auto after = before;
    CHECK(grid::changedAreas(places, before, after).isEmpty());
    after.back->insert_or_assign({9, 20}, AutomationNote{});
    const auto one = grid::changedAreas(places, before, after).getBounds();
    CHECK(one.contains(places.slot({9, 20}).getSmallestIntegerContainer()));
    CHECK(one.getWidth() < 60);
    after = before;
    after.armed = filled;
    CHECK(grid::changedAreas(places, before, after).getBounds().contains(places.slot(filled).getSmallestIntegerContainer()));
    after.back.reset();
    after.armed.reset();
    CHECK(grid::changedAreas(places, before, after).getBounds().contains(places.allSlots().getSmallestIntegerContainer()));
}

TEST_CASE("automation graph and grid share the selected slot across controls")
{
    BackGrid t;
    auto& workspace = t.context.workspace;
    REQUIRE(workspace.change(setAutomationNote(workspace.shownPlace(), filled,
        {.changes = {{"track.6.volume", 20.0}, {"master.volume", 90.0}}})));
    constexpr SlotPosition beside{6, filled.step};
    workspace.select(SlotRect::single(beside));
    t.settle();
    AutomationGraph graph(t.context, t.grid);
    graph.setSize(t.grid.getWidth(), 300);
    test::find(graph, "All Tracks").setToggleState(true, juce::sendNotificationSync);
    const auto legend = graph.selectedTarget();
    constexpr auto filledStep = static_cast<float>(filled.step);
    const auto checkRings = [&](bool expected) {
        const auto image = graph.createComponentSnapshot(graph.getLocalBounds());
        for (const float fraction : {std::sqrt(0.2f), std::sqrt(0.9f)}) {
            const auto centre = graph.position(filledStep, fraction).roundToInt();
            const auto white = [&](int dx) {
                const auto pixel = image.getPixelAt(centre.x + dx, centre.y);
                return std::min({pixel.getRed(), pixel.getGreen(), pixel.getBlue()}) > 200;
            };
            CHECK((white(7) || white(8)) == expected);
        }
    };
    checkRings(false);
    t.tap(filled);
    checkRings(true);
    t.type(juce::KeyPress(juce::KeyPress::rightKey));
    checkRings(false);

    test::Finger pointer(graph);
    pointer.press(graph.position(filledStep, std::sqrt(0.9f)));
    pointer.release();
    CHECK(workspace.selection() == SlotRect::single(filled));
    CHECK(workspace.cursor() == filled);
    REQUIRE(workspace.noteOnControls());
    CHECK(workspace.noteOnControls()->slot == filled);
    CHECK(graph.selectedTarget() == legend);
    checkRings(true);

    workspace.showSide(PatternSide::notes);
    t.tap(beside);
    pointer.press(graph.position(filledStep, std::sqrt(0.2f)));
    pointer.release();
    CHECK(workspace.side() == PatternSide::notes);
    CHECK(workspace.cursor() == filled);
    CHECK(t.slots() == t.front);
}

TEST_CASE("dragging an automation point updates both views before release and Undo restores the whole gesture")
{
    BackGrid t;
    auto& workspace = t.context.workspace;
    REQUIRE(workspace.change(setAutomationNote(workspace.shownPlace(), filled,
        {.changes = {{"track.6.volume", 4.0}, {"master.volume", 90.0}}})));
    REQUIRE(workspace.change(setAutomationNote(workspace.shownPlace(), {5, 10},
        {.changes = {{"track.6.volume", 34.0}}})));
    REQUIRE(workspace.change(setAutomationNote(workspace.shownPlace(), empty,
        {.changes = {{"master.volume", 60.0}}, .glide = true})));
    workspace.select(SlotRect::single(filled));
    t.settle();
    AutomationGraph graph(t.context, t.grid);
    graph.setSize(1000, 300);
    const auto before = t.back();
    test::Finger pointer(graph);
    pointer.press(graph.position(8, 0.2f));
    pointer.dragTo(graph.position(8, 0.7f));
    t.settle();
    CHECK(t.back().at(filled).changes.at("track.6.volume") == ControlValue{49.0});
    CHECK(t.grid.shownPicture().back == t.back());
    pointer.dragTo(graph.position(10, 0.5f));
    pointer.dragTo(graph.position(12.2f, 0.4f));
    t.settle();
    CHECK(workspace.cursor() == empty);
    CHECK(workspace.selection() == SlotRect::single(empty));
    const auto moved = t.back();
    CHECK(moved.size() == before.size());
    CHECK(moved.at({5, 10}) == before.at({5, 10}));
    REQUIRE(graph.selectedTarget());
    const auto& curve = *std::ranges::find(graph.curves(), *graph.selectedTarget(), &AutomationGraph::Curve::target);
    CHECK(curve.points.back().slot == empty);
    CHECK(curve.points.back().fraction == doctest::Approx(0.4));
    CHECK(moved.at(filled).changes == ControlChanges{{"master.volume", 90.0}});
    CHECK(moved.at(empty).changes == ControlChanges{{"master.volume", 60.0}, {"track.6.volume", 16.0}});
    CHECK(moved.at(empty).glide);
    CHECK(t.grid.shownPicture().back == moved);
    SUBCASE("Escape cancels even if the pointer is released later")
    {
        juce::Component& component = graph;
        REQUIRE(component.keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)));
        pointer.release();
        CHECK(t.back() == before);
        CHECK(workspace.cursor() == filled);
        CHECK_FALSE(t.context.editor.canRedo());
    }
    SUBCASE("release groups the value and step changes")
    {
        pointer.release();
        CHECK(t.back() == moved);
        workspace.undo();
        CHECK(t.back() == before);
    }
}

TEST_CASE("double-clicking the automation graph writes the sole control at the chosen height")
{
    BackGrid t;
    auto& workspace = t.context.workspace;
    REQUIRE(workspace.change(setAutomationNote(workspace.shownPlace(), filled,
        {.changes = {{"master.volume", 4.0}}})));
    workspace.select(SlotRect::single(filled));
    t.settle();
    AutomationGraph graph(t.context, t.grid);
    graph.setSize(1000, 300);
    SlotPosition destination = empty;
    SUBCASE("create a new note") {}
    SUBCASE("update an existing point") { destination = filled; }
    const auto before = t.back();
    const auto at = graph.position(static_cast<float>(destination.step), 0.5f);
    using Source = juce::MouseInputSource;
    juce::Component& component = graph;
    const auto now = juce::Time::getCurrentTime();
    component.mouseDoubleClick({juce::Desktop::getInstance().getMainMouseSource(), at, Mods::leftButtonModifier,
        Source::defaultPressure, Source::defaultOrientation, Source::defaultRotation, Source::defaultTiltX,
        Source::defaultTiltY, &graph, &graph, now, at, now, 2, false});
    CHECK(t.back().at(destination).changes.at("master.volume") == ControlValue{25.0});
    workspace.undo();
    CHECK(t.back() == before);
}

TEST_CASE("playback hears a dragged automation point before release")
{
    BackGrid t;
    auto& workspace = t.context.workspace;
    REQUIRE(workspace.change(setAutomationNote(workspace.shownPlace(), filled,
        {.changes = {{"master.volume", 4.0}}})));
    workspace.select(SlotRect::single(filled));
    t.settle();
    AutomationGraph graph(t.context, t.grid);
    graph.setSize(1000, 300);
    REQUIRE(graph.selectedTarget());
    const auto target = *graph.selectedTarget();
    workspace.togglePlay();
    test::Finger pointer(graph);
    pointer.press(graph.position(8, 0.2f));
    pointer.dragTo(graph.position(8, 0.7f));
    t.listen(48000);
    CHECK(t.context.engine.heardValues().at(target) == 49.0f);
    pointer.release();
}

TEST_CASE("Automation graph keeps the same control on two tracks separately editable")
{
    BackGrid t;
    auto& workspace = t.context.workspace;
    constexpr SlotPosition other{6, 8};
    REQUIRE(workspace.change(setAutomationNote(workspace.shownPlace(), filled,
        {.changes = {{"instrument.1.pan", -50.0}}})));
    REQUIRE(workspace.change(setAutomationNote(workspace.shownPlace(), other,
        {.changes = {{"instrument.1.pan", 50.0}}})));
    workspace.select(SlotRect::single(filled));
    t.settle();
    AutomationGraph graph(t.context, t.grid);
    graph.setSize(1000, 300);
    REQUIRE(graph.curves().size() == 1);
    CHECK(graph.curves().front().points.front().slot == filled);
    test::find(graph, "All Tracks").setToggleState(true, juce::sendNotificationSync);
    REQUIRE(graph.curves().size() == 2);
    CHECK(graph.curves()[0].colour != graph.curves()[1].colour);
    CHECK(graph.curves()[0].name != graph.curves()[1].name);
    test::Finger pointer(graph);
    pointer.press(graph.position(8, 0.75f));
    pointer.release();
    CHECK(workspace.cursor() == other);
    CHECK(workspace.selection() == SlotRect::single(other));
    REQUIRE(workspace.noteOnControls());
    CHECK(workspace.noteOnControls()->slot == other);
    pointer.press(graph.position(8, 0.25f));
    pointer.dragTo(graph.position(12, 0.5f));
    pointer.release();
    CHECK(workspace.cursor() == empty);
    CHECK(workspace.selection() == SlotRect::single(empty));
    CHECK(graph.selectedCurve() == graph.curves().front().id());
    CHECK(t.back().at(other).changes == ControlChanges{{"instrument.1.pan", 50.0}});
    CHECK(t.back().at(empty).changes == ControlChanges{{"instrument.1.pan", 0.0}});
    CHECK_FALSE(t.back().contains(filled));
}

TEST_CASE("All Tracks holds master volume until another track starts a Glide")
{
    test::TestGrid t;
    auto& workspace = t.context.workspace;
    REQUIRE(workspace.change(setAutomationNote(0, {0, 0}, {.changes = {{"master.volume", 20.0}}})));
    REQUIRE(workspace.change(setAutomationNote(0, {1, 8}, {.changes = {{"master.volume", 80.0}}})));
    REQUIRE(workspace.change(setAutomationNote(0, {0, 16}, {.changes = {{"master.volume", 40.0}}, .glide = true})));
    workspace.showSide(PatternSide::automation);
    workspace.select(SlotRect::single({0, 0}));
    t.settle();
    AutomationGraph graph(t.context, t.grid);
    test::find(graph, "All Tracks").setToggleState(true, juce::sendNotificationSync);
    REQUIRE(graph.curves().size() == 2);
    const auto& path = graph.curves().front().path;
    const auto jump = std::ranges::find(path, 8.0f, &juce::Point<float>::x);
    REQUIRE(jump != path.end());
    CHECK(jump->y == path.front().y);
    REQUIRE(jump + 1 != path.end());
    CHECK(jump[1].x == 8);
    CHECK(jump[1].y == doctest::Approx(graph.curves().back().points.front().fraction));
}

TEST_CASE("the automation graph follows Glide into the next column")
{
    test::TestGrid t;
    auto& workspace = t.context.workspace;
    const auto next = t.addColumn();
    // The boundary is three quarters of the way from 20 to 80. Compare heights in the graph's own scale.
    REQUIRE(workspace.change(setAutomationNote(0, {5, 0}, {.changes = {{"track.6.volume", 65.0}}})));
    REQUIRE(workspace.change(setAutomationNote(0, filled, {.changes = {{"track.6.volume", 20.0}}})));
    REQUIRE(workspace.change(setAutomationNote(next, filled, {.changes = {{"track.6.volume", 80.0}}, .glide = true})));
    workspace.showSide(PatternSide::automation);
    workspace.select(SlotRect::single(filled));
    t.settle();
    AutomationGraph graph(t.context, t.grid);
    REQUIRE(graph.curves().size() == 1);
    const auto& path = graph.curves().front().path;
    REQUIRE_FALSE(path.empty());
    CHECK(path.back().x == stepCount);
    CHECK(path.back().y == doctest::Approx(path.front().y));
}

TEST_CASE("automation graph heights and vertical edits follow the travel of each control")
{
    struct Range {
        const char* key;
        double bottom, middle, top;
        double nearestHeight = 0.5;
    };
    const Range ranges[]{
        {"track.6.volume", 0, 25, 100},
        {"group.2.volume", 0, 25, 100},
        {"master.volume", 0, 25, 100},
        {"track.6.send_1", 0, 50, 100},
        {"effect.1.eq.band.2.frequency", 20, 630, 20000},
        {"effect.1.eq.band.2.gain", -18, 0, 18},
        {"effect.1.filter.cutoff", 20, 640, 18000, 30.0 / 59},
        {"effect.1.reverb.gap_ms", 0, 79, 250, std::pow(79.0 / 250, 0.6)},
        {"effect.1.compressor.attack_ms", 1, 20, 100, 14.0 / 27},
    };
    for (const auto& range : ranges) {
        CAPTURE(std::string(range.key));
        BackGrid t;
        auto& workspace = t.context.workspace;
        REQUIRE(workspace.change(setAutomationNote(workspace.shownPlace(), filled,
            {.changes = {{range.key, range.bottom}}})));
        workspace.select(SlotRect::single(filled));
        t.settle();
        AutomationGraph graph(t.context, t.grid);
        graph.setSize(1000, 300);
        REQUIRE(graph.curves().size() == 1);
        const auto height = [&] { return graph.curves().front().points.front().fraction; };
        CHECK(height() == 0);
        test::Finger pointer(graph);
        pointer.press(graph.position(8, 0));
        pointer.dragTo(graph.position(8, 0.5f));
        CHECK(t.back().at(filled).changes.at(range.key) == ControlValue{range.middle});
        CHECK(height() == doctest::Approx(range.nearestHeight));
        pointer.dragTo(graph.position(8, 1));
        CHECK(t.back().at(filled).changes.at(range.key) == ControlValue{range.top});
        CHECK(height() == 1);
        pointer.dragTo(graph.position(8, 0));
        pointer.release();
        CHECK(t.back().at(filled).changes.at(range.key) == ControlValue{range.bottom});
    }
}

TEST_CASE("disjoint automation drag previews both clusters before one drop")
{
    BackGrid t;
    auto& w = t.context.workspace;
    REQUIRE(t.context.editor.apply(setAutomationNote(w.shownPlace(), empty, {})).ok());
    t.settle();
    CellSelection cells{{8, 5, 1, 1}};
    cells.click({12, 5}, false, true);
    w.selectCells(cells);
    const auto before = t.back();
    t.finger.press(t.centreOf(filled));
    t.finger.dragTo(t.centreOf({6, 10}));
    const Automation after{{{6, 10}, dull}, {{6, 14}, {}}};
    CHECK(t.grid.shownPicture().back == after);
    CHECK(t.back() == before);
    t.finger.release();
    CHECK(t.back() == after);
    CHECK(t.slots() == t.front);
    w.undo();
    CHECK(t.back() == before);
}

TEST_CASE("automation graph heights move smoothly between neighbouring EQ notches during Glide")
{
    BackGrid t;
    auto& workspace = t.context.workspace;
    REQUIRE(workspace.change(setEffect(0, Eq{})));
    const std::string key = "effect.1.eq.band.2.frequency";
    REQUIRE(workspace.change(setAutomationNote(workspace.shownPlace(), filled, {.changes = {{key, 630.0}}})));
    REQUIRE(workspace.change(setAutomationNote(workspace.shownPlace(), empty,
        {.changes = {{key, 670.0}}, .glide = true})));
    workspace.select(SlotRect::single(filled));
    t.settle();
    AutomationGraph graph(t.context, t.grid);
    REQUIRE(graph.curves().size() == 1);
    const auto& path = graph.curves().front().path;
    float previous = 0.5f;
    for (int step = 9; step < 12; ++step) {
        const auto point = std::ranges::find(path, static_cast<float>(step), &juce::Point<float>::x);
        REQUIRE(point != path.end());
        CHECK(point->y > previous);
        CHECK(point->y < 61.0f / 120);
        previous = point->y;
    }
}
