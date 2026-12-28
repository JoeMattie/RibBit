#include "../AtGitHub.h"
#include "../OtherSkin.h"
#include "Drawing.h"
#include "ExamplePatterns.h"
#include "TestGrid.h"
#include "look/Skins.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

using namespace iconsequence;
using grid::GridPicture;

namespace {
constexpr float inSmallestWindow = 0.75f; // How large the grid is there.
// The line is not here, because it is a component of its own. See PlayheadLineTest.cpp.
const std::vector everyStyle{PlayheadStyle::box, PlayheadStyle::dash};

GridPicture busyPicture()
{
    return test::withTails({.slots = test::busyPattern(),
                            .cursor = {2, 5},
                            .selection = {.track = 2, .step = 5, .tracks = 3, .steps = 6},
                            .playheadStep = 12,
                            .playheadStyle = PlayheadStyle::box,
                            .liftedFrom = std::nullopt});
}

template <typename Change>
GridPicture with(GridPicture picture, Change change)
{
    change(picture);
    return test::withTails(picture);
}

const auto playheadColour = juce::Colours::white;

// The text on notes and the square of a stop are as white as the playhead.
GridPicture withoutNotesAndStops(GridPicture picture)
{
    for (int track = 0; track < trackCount; ++track)
        for (int step = 0; step < stepCount; ++step)
            if (auto& slot = picture.slots.at({track, step}); !std::holds_alternative<PatternBreak>(slot))
                slot = Empty{};
    return test::withTails(picture);
}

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
    const auto centreOfGap = places.slot({7, 12}).getCentre().toInt();
    auto picture = withoutNotesAndStops(busyPicture());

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
    SUBCASE("dash")
    {
        const auto dash = whereThePlayheadIs(draw(PlayheadStyle::dash));
        CHECK(header.contains(dash));
        CHECK(dash.getWidth() >= header.getWidth() - 6);
    }
}

TEST_CASE("an END, the cursor and the selection are clearly darker than the white playhead")
{
    auto picture = GridPicture{.slots = {}, .cursor = {2, 3}, .selection = {2, 3, 3, 5}, .playheadStep = std::nullopt};
    picture.slots.at({7, 28}) = PatternBreak{};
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

TEST_CASE("a playhead in another pattern is not drawn")
{
    for (const auto style : everyStyle) {
        auto picture = withoutNotesAndStops(busyPicture());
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
        const auto twoSteps =
            places.slots(SlotRect::spanning({0, 12}, {test::lastSlot.track, 13})).withTop(0).expanded(4.0f);
        const auto changed = changedAreas(places, before, after).getBounds().toFloat();
        CHECK(twoSteps.contains(changed));
        if (style == PlayheadStyle::dash)
            CHECK(changed.getHeight() < 24.0f);
    }
    CHECK(changedAreas(places, busyPicture(), busyPicture()).isEmpty());
}

TEST_CASE("another colour of an instrument, or its Arp, redraws its notes and no others")
{
    GridPicture before;
    const std::vector<SlotPosition> itsNotes{{0, 0}, {5, 20}};
    for (const auto place : itsNotes)
        before.slots.at(place) = Note{.pitch = Pitch{60}, .instrument = InstrumentNumber{2}};
    before.slots.at({3, 9}) = Note{.pitch = Pitch{60}};
    before.slots.at({4, 9}) = Stop{};
    auto otherColour = before, otherArp = before;
    otherColour.instrumentColours[1] = juce::Colours::orange;
    otherArp.arps[1] = {0};
    for (const auto* after : {&otherColour, &otherArp}) {
        const auto changed = changedAreas(places, before, *after);
        CHECK(changed.getNumRectangles() == 2);
        for (const auto place : itsNotes)
            CHECK(changed.containsRectangle(places.slot(place).toNearestInt()));
    }
}

// Clipping can round a soft edge slightly differently. A forgotten area differs by far more.
constexpr int tooSmallToSee = 8;

TEST_CASE("with the instrument in the notes, another colour of an instrument redraws its tails too")
{
    const test::SkinForATest skin{look::withInstrumentInNotes({}, true)};
    GridPicture before;
    before.slots = test::patternWithManyTails();
    before = test::withTails(before);
    before.instrumentColours.fill(juce::Colours::blue);
    auto after = before;
    after.instrumentColours.fill(juce::Colours::orange);
    auto image = test::drawGrid(before);
    REQUIRE(test::largestDifference(image, test::drawGrid(after)) > tooSmallToSee);
    test::redrawChanges(image, before, after);
    CHECK(test::largestDifference(image, test::drawGrid(after)) <= tooSmallToSee);
}

TEST_CASE("redrawing only what changed looks the same as drawing everything")
{
    const auto start = busyPicture();
    std::vector<GridPicture> pictures{with(start, [](auto& p) { p.playheadStep = 13; }),
                                      with(start, [](auto& p) { p.playheadStep = 0; }),
                                      with(start, [](auto& p) { p.playheadStep.reset(); }),
                                      with(start, [](auto& p) { p.cursor = test::lastSlot; }),
                                      with(start, [](auto& p) { p.selection = SlotRect::single(p.cursor); }),
                                      with(start, [](auto& p) { p.selection = SlotRect::wholeGrid(); }),
                                      with(start, [](auto& p) { p.slots.at({7, 28}) = Empty{}; }),
                                      with(start, [](auto& p) { p.slots.at({0, 3}) = PatternBreak{}; }),
                                      with(start, [](auto& p) { p.slots.at({0, 0}) = PatternBreak{}; }),
                                      with(start, [](auto& p) { p.slots = SlotGrid{}; }),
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
    pictures.push_back(
        with(start, [](auto& p) { p.isSilent = {false, true, true, false, false, false, false, true}; }));
    pictures.push_back(with(start, [](auto& p) { p.instrumentColours[0] = juce::Colours::orange; }));
    pictures.push_back(with(start, [](auto& p) { p.arps.fill({0, 4, 7}); }));

    for (const auto scale : {1.0f, inSmallestWindow, 1.5f})
        for (size_t i = 0; i < pictures.size(); ++i) {
            CAPTURE(scale);
            CAPTURE(i);
            auto image = test::drawGrid(start, scale);
            test::redrawChanges(image, start, pictures[i], scale);
            CHECK(test::largestDifference(image, test::drawGrid(pictures[i], scale)) <= tooSmallToSee);
            test::redrawChanges(image, pictures[i], start, scale);
            CHECK(test::largestDifference(image, test::drawGrid(start, scale)) <= tooSmallToSee);
        }
}

TEST_CASE("while a box is drawn, even a single slot that it selects lights up")
{
    const SlotPosition slot{4, 10};
    GridPicture picture{.slots = {},
                        .cursor = slot,
                        .selection = SlotRect::single(slot),
                        .playheadStep = std::nullopt,
                        .liftedFrom = std::nullopt};
    const auto middle = places.slot(slot).getCentre().toInt();
    const auto colour = [&] { return test::drawGrid(picture).getPixelAt(middle.x, middle.y); };
    const auto asCursorOnly = colour();
    picture.isBoxBeingDrawn = true;
    CHECK(colour().getBrightness() > asCursorOnly.getBrightness() + 0.1f);
    CHECK(test::isTinted(asCursorOnly, colour(), look::colour::ribbitRed));
}

TEST_CASE("redrawing only what changed keeps up with a selection box from its press to its end")
{
    for (const auto scale : {1.0f, inSmallestWindow, 1.5f}) {
        test::TestGrid t;
        t.openPattern(test::busyPattern(), test::songWithEverySound());
        t.tap({4, 10}); // The first slot that the box selects, so that at first only the box is new.
        auto before = t.grid.shownPicture();
        auto image = test::drawGrid(before, scale);
        const auto checkRedraw = [&] {
            CAPTURE(scale);
            const auto after = t.grid.shownPicture();
            test::redrawChanges(image, before, after, scale);
            CHECK(test::largestDifference(image, test::drawGrid(after, scale)) <= tooSmallToSee);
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

        t.finger.press(start);
        t.finger.dragTo(start + juce::Point{90.0f, 60.0f});
        checkRedraw();
        t.type(juce::KeyPress{juce::KeyPress::escapeKey});
        checkRedraw();
    }
}

TEST_CASE("redrawing only what changed keeps up with a drag that changes between Move and Clone")
{
    for (const auto scale : {1.0f, inSmallestWindow, 1.5f})
        for (const auto& selected : {SlotRect::single({3, 6}), SlotRect::spanning({3, 6}, {5, 10})}) {
            test::TestGrid t;
            t.openPattern(test::busyPattern(), test::songWithEverySound());
            t.context.workspace.select(selected);
            auto before = t.grid.shownPicture();
            auto image = test::drawGrid(before, scale);
            const auto checkRedraw = [&] {
                CAPTURE(scale);
                CAPTURE(selected.tracks);
                const auto after = t.grid.shownPicture();
                test::redrawChanges(image, before, after, scale);
                CHECK(test::largestDifference(image, test::drawGrid(after, scale)) <= tooSmallToSee);
                before = after;
            };

            t.finger.press(t.centreOf({3, 6}));
            for (const auto to : {SlotPosition{3, 7}, SlotPosition{0, 31}}) { // Beside its own place, and in a corner.
                t.finger.dragTo(t.centreOf(to));
                checkRedraw();
                for (const int keys : {juce::ModifierKeys::ctrlModifier, juce::ModifierKeys::noModifiers}) {
                    t.finger.changeKeys(keys);
                    checkRedraw();
                }
            }
            t.finger.release();
            checkRedraw();
        }
}

TEST_CASE("redrawing only what changed keeps up with a copy on the pointer")
{
    for (const auto scale : {1.0f, inSmallestWindow, 1.5f})
        for (const auto& selected : {SlotRect::single({3, 6}), SlotRect::spanning({3, 6}, {5, 10})}) {
            CAPTURE(scale);
            CAPTURE(selected.tracks);
            test::TestGrid t;
            t.openPattern(test::busyPattern(), test::songWithEverySound());
            t.context.workspace.select(selected);
            auto before = t.grid.shownPicture();
            auto image = test::drawGrid(before, scale);
            const auto checkRedraw = [&] {
                const auto after = t.grid.shownPicture();
                test::redrawChanges(image, before, after, scale);
                CHECK(test::largestDifference(image, test::drawGrid(after, scale)) <= tooSmallToSee);
                before = after;
            };

            t.context.workspace.pressClone();
            for (const auto to : {SlotPosition{3, 6}, SlotPosition{3, 7}, SlotPosition{0, 31}}) {
                t.finger.moveWithNothingPressed(t.centreOf(to));
                checkRedraw();
            }
            t.finger.leave();
            checkRedraw();
            t.tap({9, 12});
            checkRedraw();
        }
}

TEST_CASE("a pointer that moves on inside a slot draws nothing again while a box is drawn")
{
    test::TestGrid t;
    const auto slot = places.slot({6, 14});
    t.finger.press(t.centreOf({3, 10}));
    t.finger.dragTo(slot.getRelativePoint(0.6f, 0.6f));
    const auto before = t.grid.shownPicture();
    t.finger.dragTo(slot.getRelativePoint(0.9f, 0.9f));
    CHECK(changedAreas(places, before, t.grid.shownPicture()).isEmpty());
    t.finger.dragTo(places.slot({6, 15}).getRelativePoint(0.6f, 0.6f));
    CHECK_FALSE(changedAreas(places, before, t.grid.shownPicture()).isEmpty());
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

// The gliding line redraws strips like these, and on Windows an edge can go missing where only its outer half is
// redrawn.
TEST_CASE("drawing any narrow strip again, upright or lying, leaves the picture as it was")
{
    auto picture = busyPicture();
    const auto selected = picture.cursor;
    picture.selection = SlotRect::single(selected);
    picture.playheadStep = selected.step + 1;
    picture.isSilent.fill(true); // Then empty slots are hollow.
    SUBCASE("around the selected slot") {}
    SUBCASE("around a block that is being copied")
    {
        picture.liftedFrom = SlotRect::single({selected.track, selected.step + 1});
        picture.landsAsCopy = true;
    }

    constexpr int narrow = 5;
    for (const auto scale : {1.0f, inSmallestWindow, 1.25f, 1.5f}) {
        CAPTURE(scale);
        const auto whole = test::drawGrid(picture, scale);
        auto image = whole.createCopy();
        const auto area = (places.slot(selected).expanded(8.0f) * scale).getSmallestIntegerContainer();
        const auto differenceIn = [&](juce::Rectangle<int> strip) {
            test::redraw(image, picture, strip, scale);
            return test::largestDifference(image.getClippedImage(strip), whole.getClippedImage(strip));
        };
        int largest = 0;
        for (int x = area.getX(); x <= area.getRight() - narrow; ++x)
            largest = std::max(largest, differenceIn(area.withX(x).withWidth(narrow)));
        for (int y = area.getY(); y <= area.getBottom() - narrow; ++y)
            largest = std::max(largest, differenceIn(area.withY(y).withHeight(narrow)));
        CHECK(largest <= 8); // Clipping can round a soft edge slightly differently.
    }
}

// Only for people to read, because the times depend on the machine. At twice the page's size, like a sharp screen.
TEST_CASE("how long a full pattern takes to draw")
{
    constexpr int rounds = 20;
    auto withChords = test::fullPattern(); // Each has another one.
    for (int slot = 0; slot < trackCount * stepCount; ++slot) {
        ArpPitches chord;
        for (const auto& [place, semitones] : {std::pair{0, 0}, {1, 1 + slot % 23}, {2, 24 + slot / 23}})
            chord.set(static_cast<size_t>(place), semitones);
        std::get<Note>(withChords.at({slot / stepCount, slot % stepCount})).arp = chord;
    }
    for (const auto& [name, slots, isMetal] : {std::tuple{std::string{"A full pattern: "}, test::fullPattern(), false},
                                               {"All of it metal: ", test::fullPattern(), true},
                                               {"All of it metal, with other chords: ", withChords, true},
                                               {"Many stops: ", test::patternWithManyStops(), false},
                                               {"Many tails: ", test::patternWithManyTails(), false}}) {
        auto picture = test::withTails({.slots = slots, .cursor = {3, 9}, .selection = SlotRect::single({3, 9})});
        if (isMetal)
            picture.arps.fill({0, 4, 7});
        test::drawGrid(picture, 2.0f); // The first one also loads the font.
        std::vector<double> times;
        for (int round = 0; round < rounds; ++round) {
            const auto start = juce::Time::getMillisecondCounterHiRes();
            test::drawGrid(picture, 2.0f);
            times.push_back(juce::Time::getMillisecondCounterHiRes() - start);
        }
        std::ranges::sort(times);
        MESSAGE(name, times.front(), " ms at best, ", times[rounds / 2], " ms usually");
    }
}

// Draws at twice the page's size, like a sharp screen or a 4K window. The best round counts, because other
// programs can slow down the rest. The computers at GitHub differ too much for a limit.
TEST_CASE("drawing keeps up with playback")
{
    constexpr float scale = 2.0f;
    constexpr int rounds = 5;
    constexpr double oneScreenRefresh = 1000.0 / 60.0;
    const auto milliseconds = [] { return juce::Time::getMillisecondCounterHiRes(); };

    const auto plain = busyPicture();
    const auto metal = with(plain, [](auto& p) { p.arps.fill({0, 4, 7}); });
    for (const auto& [name, first, style] : {std::tuple{std::string{"Plain"}, plain, PlayheadStyle::box},
                                             {"Plain", plain, PlayheadStyle::dash},
                                             {"Metal", metal, PlayheadStyle::box}}) {
        auto picture = first;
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
        MESSAGE(name, " notes, playhead style ", static_cast<int>(style), ": ", bestRound,
                " ms for each step, slowest ", slowestStep, " ms, whole grid ", milliseconds() - start, " ms");
        if (test::isAtGitHub())
            std::cout << "Found out: one step takes " << bestRound << " ms to draw, with no limit here" << std::endl;
        else
            CHECK(bestRound < oneScreenRefresh);
    }
}
