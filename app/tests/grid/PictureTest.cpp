#include "Drawing.h"
#include "ExamplePatterns.h"
#include "TestGrid.h"
#include "grid/SlotMarks.h"

#include <doctest/doctest.h>

#include <array>
#include <vector>

using namespace iconsequence;
using grid::GridPicture;
using test::drawGrid;
using test::keepToLookAt;

namespace {
// How many rows of pixels are black from one side of the grid to the other, for each track the ones from its middle to
// the middle of the next track. Black anywhere else counts as -1000.
std::array<int, trackCount> blackRowsUnderTracks(const juce::Image& image, float scale)
{
    const grid::GridLayout places{layout::areaBounds().grid.withZeroOrigin()};
    const auto halfTrack = places.slot({0, 0}).getHeight() / 2;
    std::array<int, trackCount> found{};
    for (int y = 0; y < image.getHeight(); ++y) {
        int black = 0;
        for (int x = 0; x < image.getWidth(); ++x)
            black += image.getPixelAt(x, y) == juce::Colours::black ? 1 : 0;
        if (black > 0)
            found[static_cast<size_t>(
                places.nearestSlot({0, (static_cast<float>(y) + 0.5f) / scale - halfTrack}).track)] +=
                black == image.getWidth() ? 1 : -1000;
    }
    return found;
}
} // namespace

TEST_CASE("solid black lines go from the track numbers to the last step after tracks 4, 8 and 12, and nowhere else")
{
    for (const auto& [scale, thickness] : {std::pair{0.75f, 2}, {1.0f, 2}, {1.25f, 3}, {1.5f, 3}, {2.0f, 4}}) {
        CAPTURE(scale);
        const auto image = drawGrid({.slots = {}, .cursor = {}, .selection = {}}, scale);
        std::array<int, trackCount> expected{};
        expected[3] = expected[7] = expected[11] = thickness;
        CHECK(blackRowsUnderTracks(image, scale) == expected);
    }
}

TEST_CASE("pictures to check by eye")
{
    GridPicture picture{.slots = test::busyPattern(),
                        .cursor = {2, 5},
                        .selection = {.track = 2, .step = 5, .tracks = 3, .steps = 6},
                        .playheadStep = 12,
                        .playheadStyle = PlayheadStyle::box,
                        .liftedFrom = std::nullopt};
    keepToLookAt(drawGrid(picture, 2.0f), "busy-box");
    keepToLookAt(drawGrid(picture, 1.0f), "busy-box-100");
    keepToLookAt(drawGrid(picture, 0.75f), "busy-box-smallest");
    picture.playheadStyle = PlayheadStyle::dash;
    keepToLookAt(drawGrid(picture, 2.0f), "busy-dash");
    keepToLookAt(drawGrid(GridPicture{.slots = {}, .cursor = {}, .selection = {}, .playheadStep = 0}, 2.0f), "empty");
}

TEST_CASE("pictures of the playhead, the selection and the end of the pattern together")
{
    const auto scene = [](const SlotRect& selection, int playhead) {
        return drawGrid({.slots = test::busyPattern(),
                         .cursor = {selection.track, selection.step},
                         .selection = selection,
                         .playheadStep = playhead,
                         .liftedFrom = std::nullopt},
                        1.5f);
    };
    const SlotRect several{.track = 1, .step = 3, .tracks = 4, .steps = 6};
    keepToLookAt(
        test::stacked({scene(several, 6), scene(SlotRect::single({5, 16}), 16), scene(SlotRect::single({7, 27}), 27)}),
        "colours");
}

TEST_CASE("pictures of a drag: before it, just before letting go, and after")
{
    const auto keepDrag = [](DragAction action, const SlotRect& selected, SlotPosition from, SlotPosition to,
                             const juce::String& name) {
        test::TestGrid t;
        t.openBusyPattern();
        t.context.workspace.setDragAction(action);
        t.context.workspace.select(selected);
        std::vector<juce::Image> images{drawGrid(t.grid.shownPicture())};
        t.finger.press(t.centreOf(from));
        t.finger.dragTo(t.centreOf(to));
        images.push_back(drawGrid(t.grid.shownPicture()));
        t.finger.release();
        images.push_back(drawGrid(t.grid.shownPicture()));
        keepToLookAt(test::stacked(images), name);
    };

    const SlotRect elsewhere = SlotRect::single({7, 12}), block{.track = 4, .step = 6, .tracks = 3, .steps = 3};
    keepDrag(DragAction::move, elsewhere, {3, 6}, {4, 19}, "drag-one-note-move");
    keepDrag(DragAction::copy, elsewhere, {3, 6}, {4, 19}, "drag-one-note-copy");
    keepDrag(DragAction::move, block, {5, 8}, {5, 21}, "drag-selection-move");
    keepDrag(DragAction::copy, block, {5, 8}, {5, 21}, "drag-selection-copy");
    keepDrag(DragAction::copy, elsewhere, {2, 4}, {0, 31}, "drag-copy-to-corner");
}

TEST_CASE("pictures of a stop that a right click copies: before it, and after")
{
    test::TestGrid t;
    t.openBusyPattern();
    const auto places = {SlotPosition{5, 11}, SlotPosition{7, 20}};
    for (const auto place : places)
        t.put(place, Empty{});
    t.put({2, 8}, Stop{});
    t.context.workspace.select(SlotRect::single({2, 8}));
    std::vector<juce::Image> images{drawGrid(t.grid.shownPicture(), 2.0f)};
    t.finger.held = juce::ModifierKeys::rightButtonModifier;
    for (const auto place : places)
        t.tap(place);
    images.push_back(drawGrid(t.grid.shownPicture(), 2.0f));
    keepToLookAt(test::stacked(images), "right-click-stop");
}

TEST_CASE("pictures of a right drag copy: before it, just before letting go, and after")
{
    constexpr SlotPosition note{5, 8};
    test::TestGrid t;
    t.openBusyPattern();
    t.pressRight(note);
    std::vector<juce::Image> images{drawGrid(t.grid.shownPicture())};
    t.finger.dragTo(t.centreOf(note) - juce::Point{0.0f, 33.0f});
    images.push_back(drawGrid(t.grid.shownPicture()));
    t.finger.release();
    images.push_back(drawGrid(t.grid.shownPicture()));
    keepToLookAt(test::stacked(images), "right-drag-note");
}

TEST_CASE("pictures of a note cloned with the middle button: before it, just before letting go, and after")
{
    test::TestGrid t;
    t.openBusyPattern();
    t.pressMiddle({4, 16});
    std::vector<juce::Image> images{drawGrid(t.grid.shownPicture())};
    t.finger.dragTo(t.centreOf({4, 20}));
    images.push_back(drawGrid(t.grid.shownPicture()));
    t.finger.release();
    images.push_back(drawGrid(t.grid.shownPicture()));
    keepToLookAt(test::stacked(images), "middle-clone");
}

TEST_CASE("pictures of a selection box: just before letting go, and after")
{
    const auto keepBox = [](juce::Point<float> from, juce::Point<float> to, const juce::String& name) {
        test::TestGrid t;
        t.openBusyPattern();
        t.finger.press(from);
        t.finger.dragTo(to);
        std::vector<juce::Image> images{drawGrid(t.grid.shownPicture(), 2.0f)};
        t.finger.release();
        images.push_back(drawGrid(t.grid.shownPicture(), 2.0f));
        keepToLookAt(test::stacked(images), name);
    };

    const test::TestGrid t;
    const auto at = [&](SlotPosition slot, float across, float down) {
        return t.grid.slotPlaces().slot(slot).getRelativePoint(across, down);
    };
    keepBox(at({7, 18}, 0.3f, 0.25f), at({4, 7}, 0.7f, 0.2f), "box-near-half");
    keepBox(at({7, 18}, 0.7f, 0.75f), at({4, 7}, 0.3f, 0.2f), "box-far-half");
    keepBox(at({6, 7}, 0.3f, 0.2f), at({6, 19}, 0.7f, 0.35f), "box-flat");
    keepBox(at({1, 9}, 0.2f, 0.3f), at({6, 9}, 0.35f, 0.7f), "box-flat-down");
}

TEST_CASE("pictures of the first look of the app, in the usual and in the smallest window")
{
    look::AppLookAndFeel appLook;
    juce::LookAndFeel::setDefaultLookAndFeel(&appLook);
    {
        AppModel model{std::make_unique<juce::PropertySet>()};
        PageView page{model};
        for (const auto& [size, name] :
             {std::pair{juce::Point{1280, 800}, "first-look-usual"}, {juce::Point{960, 600}, "first-look-smallest"}}) {
            page.setSize(size.x, size.y);
            keepToLookAt(page.createComponentSnapshot(page.getLocalBounds()), name);
            keepToLookAt(page.createComponentSnapshot(page.getLocalBounds(), true, 2.0f),
                         name + juce::String{"-sharp"});
        }
    }
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
}

TEST_CASE("the page shows the green of the frog, and neither the aqua it had before nor the blue of JUCE")
{
    look::AppLookAndFeel appLook;
    juce::LookAndFeel::setDefaultLookAndFeel(&appLook);
    {
        test::TestGrid t;
        t.openBusyPattern();
        PageView page{t.model};
        page.setSize(1280, 800);
        const auto image = page.createComponentSnapshot(page.getLocalBounds());
        const auto pixelsOf = [&](juce::Colour colour) {
            int count = 0;
            for (int y = 0; y < image.getHeight(); ++y)
                for (int x = 0; x < image.getWidth(); ++x)
                    count += image.getPixelAt(x, y) == colour ? 1 : 0;
            return count;
        };
        CHECK(pixelsOf(look::colour::ribbitGreen) > 1000);
        CHECK(pixelsOf(juce::Colour{0xff5fe3b5}) == 0);
        CHECK(pixelsOf(juce::Colour{0xff42a2c8}) == 0);
    }
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
}

TEST_CASE("a picture of the whole page with notes")
{
    test::TestGrid t;
    t.openBusyPattern();
    t.selectBox({4, 8}, {6, 12});

    PageView page{t.model};
    page.setSize(1920, 1200);
    keepToLookAt(page.createComponentSnapshot(page.getLocalBounds()), "page");
}

TEST_CASE("Offset leaves a recessed source and moves the key to its audible position")
{
    const grid::GridLayout layout{iconsequence::layout::areaBounds().grid.withZeroOrigin()};
    constexpr SlotPosition source{2, 8};
    const auto slot = layout.slot(source);
    GridPicture empty{.slots = {}, .cursor = {}, .selection = {}};
    auto onBeat = empty;
    onBeat.slots.at(source) = Note{};
    auto late = onBeat;
    std::get<Note>(late.slots.at(source)).offset = NoteOffset(12);
    for (const float scale : {0.75f, 1.0f}) {
        auto image = drawGrid(onBeat, scale);
        const auto delayed = drawGrid(late, scale);
        const auto sample = [&](float x) { return (slot.getRelativePoint(x, 0.6f) * scale).roundToInt(); };
        const auto pixel = [&](const juce::Image& grid, float x) {
            const auto p = sample(x);
            return grid.getPixelAt(p.x, p.y);
        };
        CHECK(pixel(delayed, 0.25f) != pixel(image, 0.25f));
        const auto surface = pixel(drawGrid(empty, scale), 0.25f);
        const auto socket = pixel(delayed, 0.25f);
        CHECK(socket.getBrightness() == doctest::Approx(surface.getBrightness() * 0.58f).epsilon(0.008));
        CHECK(pixel(delayed, 1.25f) != pixel(image, 1.25f));
        test::redrawChanges(image, onBeat, late, scale);
        CHECK(test::largestDifference(image, delayed) <= 2);
        test::redrawChanges(image, late, onBeat, scale);
        CHECK(test::largestDifference(image, drawGrid(onBeat, scale)) <= 2);
    }
}

namespace {
int pitchWidth(const juce::Image& image, juce::Rectangle<float> cell, float scale)
{
    const auto area = (cell.reduced(8.0f, 5.0f) * scale).toNearestInt();
    juce::Rectangle<int> letters;
    for (int y = area.getY(); y < area.getBottom(); ++y)
        for (int x = area.getX(); x < area.getRight(); ++x) {
            const auto ink = image.getPixelAt(x, y);
            if (std::min({ink.getRed(), ink.getGreen(), ink.getBlue()}) > 180)
                letters = letters.getUnion({x, y, 1, 1});
        }
    return letters.getWidth();
}
} // namespace

TEST_CASE("Offset moves the key only while the next step is free")
{
    test::TestGrid t;
    constexpr SlotPosition source{3, 12};
    t.put(source, Note{});
    t.tap(source);
    t.context.workspace.setOffset(NoteOffset{18}, nullptr);
    t.settle();
    CHECK(std::get<Note>(t.slots().at(source)).offset == NoteOffset{18});
    PageView page{t.model};
    page.setSize(1280, 800);
    keepToLookAt(page.createComponentSnapshot(page.getLocalBounds()), "shifted1280");

    t.put({3, 13}, Note{});
    t.context.workspace.setOffset(NoteOffset{12}, nullptr);
    t.settle();
    CHECK(std::get<Note>(t.slots().at(source)).offset == NoteOffset{});
    t.context.workspace.undo();
    CHECK(std::get<Note>(t.slots().at(source)).offset == NoteOffset{18});
}

TEST_CASE("Offset keeps the whole pitch readable at the last step")
{
    constexpr SlotPosition last{3, stepCount - 1};
    test::TestGrid t;
    t.put({3, stepCount - 2}, Note{.pitch = Pitch{65}});
    t.put(last, Note{});
    t.tap(last);
    const auto before = t.grid.shownPicture();
    t.context.workspace.setOffset(NoteOffset{21}, nullptr);
    t.settle();
    REQUIRE(t.context.workspace.cursor() == last);
    const auto after = t.grid.shownPicture();
    REQUIRE(std::get<Note>(after.slots.at(last)).offset == NoteOffset{21});
    const auto cell = t.grid.slotPlaces().slot(last);
    const auto key = grid::markBounds(cell, after.slots.at(last));
    CHECK(key.getX() == doctest::Approx(cell.getX() + cell.getWidth() * 0.875f));
    for (const int width : {1280, 960}) {
        CAPTURE(width);
        const auto scale = static_cast<float>(width) / 1280.0f;
        const auto onGrid = drawGrid(before, scale);
        const auto delayed = drawGrid(after, scale);
        REQUIRE(pitchWidth(onGrid, cell, scale) > 0);
        CHECK(pitchWidth(delayed, cell, scale) >= pitchWidth(onGrid, cell, scale) - 1);
        const auto neighbour = (t.grid.slotPlaces().slot({3, stepCount - 2}).reduced(2) * scale).toNearestInt();
        CHECK(test::largestDifference(onGrid.getClippedImage(neighbour), delayed.getClippedImage(neighbour)) == 0);
        auto partial = delayed.createCopy();
        const auto label = (cell.reduced(5) * scale).toNearestInt();
        partial.clear(label);
        test::redraw(partial, after, juce::RectangleList<int>{label}, scale);
        CHECK(test::largestDifference(partial, delayed) <= 2);
        PageView page{t.model};
        page.setSize(width, width * 5 / 8);
        keepToLookAt(page.createComponentSnapshot(page.getLocalBounds()), "edge" + juce::String(width));
    }
}

TEST_CASE("Offset keeps adjacent pitches readable at steps 31 and 32")
{
    constexpr SlotPosition first{0, 30}, last{0, 31};
    for (const bool glide : {false, true}) {
        test::TestGrid t;
        SlotGrid saved;
        saved.at(first) = Note{.pitch = Pitch{60}, .offset = NoteOffset{21}};
        t.openPattern(saved);
        t.tap({0, 29});
        const auto alone = t.grid.shownPicture();
        saved.at(last) = Note{.pitch = Pitch{63}, .glide = glide, .offset = NoteOffset{21}};
        t.openPattern(saved);
        t.tap({0, 29});
        const auto pair = t.grid.shownPicture();
        for (const int width : {960, 1280}) {
            CAPTURE(width);
            CAPTURE(glide);
            const auto scale = static_cast<float>(width) / 1280.0f;
            const auto image = drawGrid(pair, scale);
            for (const auto position : {first, last}) {
                CAPTURE(position.step);
                const auto cell = t.grid.slotPlaces().slot(position);
                const auto key = grid::markBounds(cell, pair.slots.at(position));
                CHECK(key.getX() == doctest::Approx(cell.getX() + cell.getWidth() * 0.875f));
                CHECK(pitchWidth(image, cell, scale) > cell.getWidth() * scale / 3);
            }
            auto partial = drawGrid(alone, scale);
            test::redrawChanges(partial, alone, pair, scale);
            CHECK(test::largestDifference(partial, image) <= 2);
            test::redrawChanges(partial, pair, alone, scale);
            CHECK(test::largestDifference(partial, drawGrid(alone, scale)) <= 2);

            PageView page{t.model};
            page.setSize(width, width * 5 / 8);
            keepToLookAt(page.createComponentSnapshot(page.getLocalBounds()),
                         juce::String(glide ? "glide" : "plain") + juce::String(width));
        }
    }
}

TEST_CASE("Offset keeps three adjacent pitches readable at the right edge")
{
    test::TestGrid t;
    SlotGrid saved;
    for (int step = 29; step < 31; ++step)
        saved.at({0, step}) = Note{.pitch = Pitch{30 + step}, .offset = NoteOffset{21}};
    t.openPattern(saved);
    const auto before = t.grid.shownPicture();
    saved.at({0, 31}) = Note{.pitch = Pitch{61}, .offset = NoteOffset{21}};
    t.openPattern(saved);
    const auto after = t.grid.shownPicture();
    for (const float scale : {0.75f, 1.0f}) {
        const auto image = drawGrid(after, scale);
        for (int step = 29; step < 32; ++step) {
            CAPTURE(step);
            const auto cell = t.grid.slotPlaces().slot({0, step});
            CHECK(pitchWidth(image, cell, scale) > cell.getWidth() * scale / 3);
        }
        auto partial = drawGrid(before, scale);
        test::redrawChanges(partial, before, after, scale);
        CHECK(test::largestDifference(partial, image) <= 2);
        test::redrawChanges(partial, after, before, scale);
        CHECK(test::largestDifference(partial, drawGrid(before, scale)) <= 2);
    }
}
