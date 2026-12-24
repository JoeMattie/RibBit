#include "Drawing.h"
#include "TestGrid.h"
#include "grid/SlotMarks.h"

#include <doctest/doctest.h>

using namespace iconsequence;
using Mods = juce::ModifierKeys;

namespace {
const Note note{.pitch = Pitch{60}, .instrument = InstrumentNumber{5}, .velocity = Velocity{37}};
constexpr SlotRect noteWithTail{.track = 2, .step = 6, .tracks = 1, .steps = 4};

void hold(Pattern& pattern, int track, int firstStep, int steps)
{
    for (int step = firstStep; step < firstStep + steps; ++step)
        pattern.at({track, step}) = Hold{};
}

Pattern patternWithTail()
{
    Pattern pattern;
    pattern.at({2, 6}) = note;
    hold(pattern, 2, 7, 3);
    return pattern;
}

struct GridWithTail : test::TestGrid {
    GridWithTail()
    {
        auto song = context.editor.song();
        song.instruments.resize(5);
        song.patterns.front().slots = patternWithTail().slots;
        REQUIRE(context.editor.open(song).ok());
        settle();
    }
};

// How often this colour begins on the way through these slots, along the upper bar of their marks.
int timesColourBegins(const Pattern& pattern, const SlotRect& slots, juce::Colour colour)
{
    constexpr float scale = 2.0f;
    const grid::GridLayout places{layout::areaBounds().grid.withZeroOrigin()};
    const auto image =
        test::drawGrid({.pattern = pattern, .cursor = {7, 31}, .selection = SlotRect::single({7, 31})}, scale);
    const auto way = (places.slots(slots) * scale).toNearestInt();
    const auto y = way.getCentreY() - 10;
    int times = 0;
    for (int x = way.getX(); x < way.getRight(); ++x)
        times += image.getPixelAt(x, y) == colour && image.getPixelAt(x - 1, y) != colour ? 1 : 0;
    return times;
}
} // namespace

TEST_CASE("a hold mark is a lighter colour of its note, and is dimmed when it follows no note")
{
    auto pattern = patternWithTail();
    const auto itsColour = grid::holdLook(pattern, {2, 7}).colour;
    CHECK(itsColour.getPerceivedBrightness() > grid::fillColour(note).getPerceivedBrightness());
    CHECK(itsColour.getHue() == doctest::Approx(grid::fillColour(note).getHue()).epsilon(0.01));
    hold(pattern, 2, 12, 2); // After a gap.
    hold(pattern, 4, 0, 2);  // From step 1, so it can go on from the pattern before.
    pattern.at({5, 3}) = note;
    pattern.at({5, 4}) = PatternBreak{};
    hold(pattern, 5, 5, 1); // After a break.

    for (const int step : {7, 8, 9})
        CHECK(grid::holdLook(pattern, {2, step}) == grid::HoldLook{.colour = itsColour});
    for (const SlotPosition loose : {SlotPosition{2, 12}, SlotPosition{2, 13}, SlotPosition{5, 5}})
        CHECK(grid::holdLook(pattern, loose).isDimmed);
    for (const SlotPosition carriedOn : {SlotPosition{4, 0}, SlotPosition{4, 1}})
        CHECK_FALSE(grid::holdLook(pattern, carriedOn).isDimmed);
}

TEST_CASE("every extra step has a mark of its own, and a dimmed one also has another shape")
{
    auto pattern = patternWithTail();
    const SlotRect tail{.track = 2, .step = 7, .tracks = 1, .steps = 3};
    const auto itsColour = grid::holdLook(pattern, {2, 7}).colour;
    CHECK(timesColourBegins(pattern, tail, itsColour) == 3);

    pattern.at({2, 6}) = Empty{};
    CHECK(timesColourBegins(pattern, tail, itsColour) == 0);
    CHECK(timesColourBegins(pattern, tail, grid::holdLook(pattern, {2, 7}).colour) > 2 * 3);
}

TEST_CASE("a tap on a mark is silent and puts the cursor there")
{
    GridWithTail t;
    REQUIRE(t.context.toggles.isOn(Toggle::hearTappedNote));
    t.finger.press(t.centreOf({2, 8}));
    CHECK_FALSE(t.isSounding());
    t.finger.release();
    CHECK(t.context.workspace.cursor() == SlotPosition{2, 8});
    CHECK(t.context.workspace.selection() == SlotRect::single({2, 8}));
    CHECK(t.context.workspace.velocity() == Velocity{127}); // Only a note moves the slider.

    t.finger.press(t.centreOf({2, 6}));
    CHECK(t.isSounding());
    t.finger.release();
}

TEST_CASE("a drag that starts on a mark draws a selection box, whatever is held and also after a tap on it")
{
    for (const auto held : {static_cast<int>(Mods::leftButtonModifier), Mods::leftButtonModifier | Mods::ctrlModifier,
                            static_cast<int>(Mods::rightButtonModifier)})
        for (const auto action : {DragAction::move, DragAction::copy})
            for (const auto isTappedBefore : {false, true}) {
                CAPTURE(held);
                CAPTURE(isTappedBefore);
                GridWithTail t;
                t.context.workspace.setDragAction(action);
                const auto before = t.pattern();
                if (isTappedBefore)
                    t.tap({2, 8});
                t.dragHolding(held, {2, 8}, {4, 12});
                CHECK(t.context.workspace.selection() == SlotRect::spanning({2, 8}, {4, 12}));
                CHECK(t.pattern() == before);
            }
}

TEST_CASE("a mark in a selection takes the whole selection along, so a note moves with its tail")
{
    GridWithTail t;
    t.context.workspace.select(noteWithTail);
    t.drag({2, 8}, {5, 18});
    Pattern expected{.id = t.pattern().id};
    expected.at({5, 16}) = note;
    hold(expected, 5, 17, 3);
    CHECK(t.pattern() == expected);
    CHECK(t.context.workspace.selection() == SlotRect{.track = 5, .step = 16, .tracks = 1, .steps = 4});
}

TEST_CASE("a note that is dragged away leaves its marks behind, dimmed already before the release")
{
    GridWithTail t;
    t.finger.press(t.centreOf({2, 6}));
    t.finger.dragTo(t.centreOf({5, 16}));
    CHECK(grid::holdLook(t.grid.shownPicture().pattern, {2, 7}).isDimmed);
    t.finger.release();
    CHECK(t.pattern().at({5, 16}) == Slot{note});
    CHECK(t.pattern().at({5, 17}) == Slot{Empty{}});
    for (const int step : {7, 8, 9})
        CHECK(t.pattern().at({2, step}) == Slot{Hold{}});
}
