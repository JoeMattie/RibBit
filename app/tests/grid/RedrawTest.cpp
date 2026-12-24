#include "Drawing.h"
#include "ExamplePatterns.h"
#include "TestGrid.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <limits>
#include <vector>

using namespace iconsequence;
using grid::GridPicture;

namespace {
const std::vector everyStyle{PlayheadStyle::box, PlayheadStyle::lineBehindNotes, PlayheadStyle::lineInFrontOfNotes,
                             PlayheadStyle::dash};

GridPicture busyPicture()
{
    return {.pattern = test::busyPattern(),
            .cursor = {2, 5},
            .selection = {.track = 2, .step = 5, .tracks = 3, .steps = 6},
            .playheadStep = 12,
            .playheadStyle = PlayheadStyle::box,
            .liftedFrom = std::nullopt};
}

template <typename Change>
GridPicture with(GridPicture picture, Change change)
{
    change(picture);
    return picture;
}

// The largest difference in any colour channel of any pixel, from 0 to 255.
int largestDifference(const juce::Image& a, const juce::Image& b)
{
    REQUIRE(a.getBounds() == b.getBounds());
    int largest = 0;
    for (int y = 0; y < a.getHeight(); ++y)
        for (int x = 0; x < a.getWidth(); ++x) {
            const auto first = a.getPixelAt(x, y), second = b.getPixelAt(x, y);
            largest = std::max({largest, std::abs(first.getRed() - second.getRed()),
                                std::abs(first.getGreen() - second.getGreen()),
                                std::abs(first.getBlue() - second.getBlue())});
        }
    return largest;
}

const auto playheadColour = juce::Colours::white;

// The smallest rectangle around every pixel in the playhead's own colour.
juce::Rectangle<int> whereThePlayheadIs(const juce::Image& image)
{
    juce::Rectangle<int> area;
    for (int y = 0; y < image.getHeight(); ++y)
        for (int x = 0; x < image.getWidth(); ++x)
            if (image.getPixelAt(x, y) == playheadColour)
                area = area.getUnion({x, y, 1, 1});
    return area;
}

const grid::GridLayout places{layout::areaBounds().grid.withZeroOrigin()};
} // namespace

TEST_CASE("each playhead style marks the right column in its own way")
{
    const auto column = places.slots(grid::wholeStep(12)).toNearestInt();
    const auto header = places.header(12).toNearestInt();
    const auto centreOfNote = places.slot({0, 12}).getCentre().toInt();
    const auto centreOfGap = places.slot({7, 12}).getCentre().toInt();
    auto picture = busyPicture();

    const auto draw = [&](PlayheadStyle style) {
        picture.playheadStyle = style;
        return test::drawGrid(picture);
    };

    SUBCASE("box")
    {
        const auto image = draw(PlayheadStyle::box);
        const auto box = whereThePlayheadIs(image);
        CHECK(column.expanded(2).contains(box));
        CHECK(box.contains(column.reduced(2)));
        CHECK(image.getPixelAt(centreOfGap.x, centreOfGap.y) != playheadColour);
    }
    SUBCASE("line in front of the notes")
    {
        const auto image = draw(PlayheadStyle::lineInFrontOfNotes);
        const auto line = whereThePlayheadIs(image);
        CHECK(line.getWidth() <= 4);
        CHECK(line.getHeight() >= column.getHeight() - 2);
        CHECK(std::abs(line.getCentreX() - column.getCentreX()) <= 1);
        CHECK(image.getPixelAt(centreOfNote.x, centreOfNote.y) == playheadColour);
        CHECK(image.getPixelAt(centreOfGap.x, centreOfGap.y) == playheadColour);
    }
    SUBCASE("line behind the notes")
    {
        const auto image = draw(PlayheadStyle::lineBehindNotes);
        CHECK(whereThePlayheadIs(image).getWidth() <= 4);
        CHECK(image.getPixelAt(centreOfNote.x, centreOfNote.y) != playheadColour);
        CHECK(image.getPixelAt(centreOfGap.x, centreOfGap.y) == playheadColour);
    }
    SUBCASE("dash")
    {
        const auto dash = whereThePlayheadIs(draw(PlayheadStyle::dash));
        CHECK(header.contains(dash));
        CHECK(dash.getWidth() >= header.getWidth() - 6);
    }
}

TEST_CASE("a note has the colour that its instrument has everywhere")
{
    for (const auto number : {1, 2, 8, 9}) {
        GridPicture picture{.pattern = {}, .cursor = {7, 0}, .selection = SlotRect::single({7, 0})};
        picture.pattern.at({3, 10}) = Note{.instrument = InstrumentNumber{number}};
        const auto besideTheName = places.slot({3, 10}).getRelativePoint(0.5f, 0.1f).toInt();
        CHECK(test::drawGrid(picture).getPixelAt(besideTheName.x, besideTheName.y) == look::instrumentColour(number));
    }
}

TEST_CASE("marks, the cursor and the selection are clearly darker than the white playhead")
{
    auto picture =
        GridPicture{.pattern = {}, .cursor = {2, 3}, .selection = {2, 3, 3, 5}, .playheadStep = std::nullopt};
    picture.pattern.at({4, 12}) = Hold{};
    picture.pattern.at({5, 0}) = Hold{}; // Can go on from the pattern before, so it is not dimmed.
    picture.pattern.at({7, 28}) = PatternBreak{};
    const auto brightest = [](const juce::Image& image) {
        float most = 0;
        for (int y = 0; y < image.getHeight(); ++y)
            for (int x = 0; x < image.getWidth(); ++x)
                most = std::max(most, image.getPixelAt(x, y).getPerceivedBrightness());
        return most;
    };
    CHECK(brightest(test::drawGrid(picture)) < 0.85f);
    picture.playheadStep = 16;
    CHECK(brightest(test::drawGrid(picture)) > 0.99f);
}

TEST_CASE("the cursor, the edge of the selection and the box of a drag are aqua")
{
    constexpr float scale = 2.0f; // Or the thin dashes of the box fill no pixel completely.
    const auto isAquaIn = [](const juce::Image& image, juce::Rectangle<float> area) {
        const auto pixels = (area * scale).toNearestInt();
        for (int y = pixels.getY(); y < pixels.getBottom(); ++y)
            for (int x = pixels.getX(); x < pixels.getRight(); ++x)
                if (image.getPixelAt(x, y) == look::colour::active)
                    return true;
        return false;
    };
    auto picture = GridPicture{.pattern = {}, .cursor = {2, 3}, .selection = {2, 3, 3, 5}};
    const auto lastSlot = places.slot({4, 7}), emptySlot = places.slot({6, 20});
    auto image = test::drawGrid(picture, scale);
    CHECK(isAquaIn(image, places.slot({2, 3})));
    CHECK(isAquaIn(image, places.trackLabel(2)));
    CHECK(isAquaIn(image, lastSlot.withTrimmedLeft(30.0f)));
    CHECK(isAquaIn(image, lastSlot.withTrimmedTop(30.0f)));
    CHECK_FALSE(isAquaIn(image, emptySlot));

    picture.selectionBox = emptySlot.reduced(10.0f);
    image = test::drawGrid(picture, scale);
    CHECK(isAquaIn(image, emptySlot));
}

TEST_CASE("the middle of the grid looks like the change between any other two beats")
{
    const auto image = test::drawGrid({.pattern = {}, .cursor = {}, .selection = {}});
    const auto anywhere = places.slot({3, 8}).toNearestInt(), middle = places.slot({3, 16}).toNearestInt();
    for (int y = 0; y < middle.getHeight(); ++y)
        for (int x = -5; x < 5; ++x)
            CHECK(image.getPixelAt(middle.getX() + x, middle.getY() + y) ==
                  image.getPixelAt(anywhere.getX() + x, anywhere.getY() + y));
}

TEST_CASE("a playhead in another pattern is not drawn")
{
    for (const auto style : everyStyle) {
        auto picture = busyPicture();
        picture.playheadStyle = style;
        picture.playheadStep.reset();
        CHECK(whereThePlayheadIs(test::drawGrid(picture)).isEmpty());
    }
}

TEST_CASE("a moving playhead redraws only the step it leaves and the one it enters")
{
    for (const auto style : everyStyle) {
        auto before = busyPicture();
        before.playheadStyle = style;
        auto after = before;
        after.playheadStep = 13;
        const auto twoSteps = places.slots(SlotRect::spanning({0, 12}, {7, 13})).withTop(0).expanded(4.0f);
        const auto changed = changedAreas(places, before, after).getBounds().toFloat();
        CHECK(twoSteps.contains(changed));
        if (style == PlayheadStyle::dash)
            CHECK(changed.getHeight() < 24.0f);
    }
    CHECK(changedAreas(places, busyPicture(), busyPicture()).isEmpty());
}

// Clipping can round a soft edge slightly differently. A forgotten area differs by far more.
constexpr int tooSmallToSee = 8;

TEST_CASE("redrawing only what changed looks the same as drawing everything")
{
    const auto start = busyPicture();
    std::vector<GridPicture> pictures{with(start, [](auto& p) { p.playheadStep = 13; }),
                                      with(start, [](auto& p) { p.playheadStep = 0; }),
                                      with(start, [](auto& p) { p.playheadStep.reset(); }),
                                      with(start, [](auto& p) { p.cursor = {7, 31}; }),
                                      with(start, [](auto& p) { p.selection = SlotRect::single(p.cursor); }),
                                      with(start, [](auto& p) { p.selection = SlotRect::wholePattern(); }),
                                      with(start, [](auto& p) { p.pattern.at({7, 28}) = Empty{}; }),
                                      with(start, [](auto& p) { p.pattern.at({0, 3}) = PatternBreak{}; }),
                                      with(start, [](auto& p) { p.pattern.at({0, 0}) = PatternBreak{}; }),
                                      with(start, [](auto& p) { p.pattern = Pattern{}; }),
                                      with(start, [](auto& p) { p.pattern.at({4, 0}) = Empty{}; }), // Dims a tail.
                                      with(start, [](auto& p) { p.pattern.at({7, 0}) = Note{}; }),  // Colours one.
                                      with(start,
                                           [](auto& p) {
                                               p.liftedFrom = p.selection;
                                               p.selection.step = 26;
                                               p.cursor.step = 26;
                                           }),
                                      with(start, [](auto& p) {
                                          p.liftedFrom = p.selection;
                                          p.landsAsCopy = true;
                                          p.selection = {.track = 5, .step = 14, .tracks = 3, .steps = 6};
                                          p.cursor = {5, 14};
                                      })};
    for (const auto style : everyStyle)
        pictures.push_back(with(start, [&](auto& p) { p.playheadStyle = style; }));

    for (const auto scale : {1.0f, 0.6f, 1.5f})
        for (size_t i = 0; i < pictures.size(); ++i) {
            CAPTURE(scale);
            CAPTURE(i);
            auto image = test::drawGrid(start, scale);
            test::redrawChanges(image, start, pictures[i], scale);
            CHECK(largestDifference(image, test::drawGrid(pictures[i], scale)) <= tooSmallToSee);
            test::redrawChanges(image, pictures[i], start, scale);
            CHECK(largestDifference(image, test::drawGrid(start, scale)) <= tooSmallToSee);
        }
}

TEST_CASE("while a box is drawn, even a single slot that it selects lights up")
{
    const SlotPosition slot{4, 10};
    GridPicture picture{.pattern = {},
                        .cursor = slot,
                        .selection = SlotRect::single(slot),
                        .playheadStep = std::nullopt,
                        .liftedFrom = std::nullopt};
    const auto middle = places.slot(slot).getCentre().toInt();
    const auto brightness = [&] { return test::drawGrid(picture).getPixelAt(middle.x, middle.y).getBrightness(); };
    const auto asCursorOnly = brightness();
    picture.selectionBox = places.slot(slot).reduced(5.0f);
    CHECK(brightness() > asCursorOnly + 0.1f);
}

TEST_CASE("redrawing only what changed keeps up with a selection box from its press to its end")
{
    for (const auto scale : {1.0f, 0.6f, 1.5f}) {
        test::TestGrid t;
        t.openBusyPattern();
        t.tap({4, 10}); // The first slot that the box selects, so that at first only the box is new.
        auto before = t.grid.shownPicture();
        auto image = test::drawGrid(before, scale);
        const auto checkRedraw = [&] {
            CAPTURE(scale);
            const auto after = t.grid.shownPicture();
            test::redrawChanges(image, before, after, scale);
            CHECK(largestDifference(image, test::drawGrid(after, scale)) <= tooSmallToSee);
            before = after;
        };

        const auto start = places.slot({4, 9}).getRelativePoint(0.9f, 0.5f);
        t.finger.press(start);
        for (const juce::Point<float> way :
             {juce::Point{10.0f, 0.0f}, juce::Point{12.0f, 3.0f}, juce::Point{90.0f, 60.0f}, juce::Point{95.0f, 60.0f},
              juce::Point{-300.0f, -150.0f}, juce::Point{2000.0f, 2000.0f}, juce::Point{0.0f, 0.0f},
              juce::Point{40.0f, 200.0f}}) {
            t.finger.dragTo(start + way);
            checkRedraw();
        }
        t.finger.release();
        checkRedraw();
    }
}

TEST_CASE("a step of playback draws no more than the old and the new step again")
{
    constexpr float roomForOutlines = 1.25f;
    const auto step = places.slots(grid::wholeStep(0)).getUnion(places.header(0));
    const auto twoSteps = 2 * step.getWidth() * step.getHeight();
    for (const auto style : everyStyle)
        for (int now = 0; now < stepCount; ++now) {
            auto before = busyPicture();
            before.playheadStyle = style;
            before.playheadStep = now;
            auto after = before;
            after.playheadStep = (now + 1) % stepCount;
            int area = 0;
            for (const auto& part : grid::changedAreas(places, before, after))
                area += part.getWidth() * part.getHeight();
            CHECK(area > 0);
            CHECK(static_cast<float>(area) < twoSteps * roomForOutlines);
        }
}

// Draws at twice the page's size, like a sharp screen or a 4K window. The best round counts, because other
// programs can slow down the rest. The computers at GitHub differ too much for a limit.
TEST_CASE("drawing keeps up with playback")
{
    constexpr float scale = 2.0f;
    constexpr int rounds = 5;
    constexpr double oneScreenRefresh = 1000.0 / 60.0;
    const auto isAtGitHub = juce::SystemStats::getEnvironmentVariable("GITHUB_ACTIONS", {}).isNotEmpty();
    const auto milliseconds = [] { return juce::Time::getMillisecondCounterHiRes(); };

    for (const auto style : everyStyle) {
        auto picture = busyPicture();
        picture.playheadStyle = style;
        auto image = test::drawGrid(picture, scale);

        auto bestRound = std::numeric_limits<double>::max(), slowestStep = 0.0;
        for (int round = 0; round < rounds; ++round) {
            double total = 0;
            for (int step = 0; step < stepCount; ++step) {
                auto next = picture;
                next.playheadStep = step;
                const auto start = milliseconds();
                test::redrawChanges(image, picture, next, scale);
                const auto taken = milliseconds() - start;
                total += taken;
                slowestStep = std::max(slowestStep, taken);
                picture = next;
            }
            bestRound = std::min(bestRound, total / stepCount);
        }

        const auto start = milliseconds();
        test::drawGrid(picture, scale);
        MESSAGE("playhead style ", static_cast<int>(style), ": ", bestRound, " ms for each step, slowest ", slowestStep,
                " ms, whole grid ", milliseconds() - start, " ms");
        if (!isAtGitHub)
            CHECK(bestRound < oneScreenRefresh);
    }
}
