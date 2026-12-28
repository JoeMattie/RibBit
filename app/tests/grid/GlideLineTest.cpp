// The lines on the back that lead to automation notes with Glide.

#include "Drawing.h"
#include "TestGrid.h"
#include "core/edit/AutomationCommands.h"
#include "core/edit/SongCommands.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>

using namespace iconsequence;
using namespace iconsequence::test;
using grid::GlideLine;
using grid::GlideLines;

namespace {
const std::string on{"on"}, off{"off"}, saw{"saw"}, hiss{"hiss"};

struct GlideGrid : TestGrid {
    explicit GlideGrid(const Automation& notes = {}, const SlotGrid& front = {})
    {
        openPattern(front);
        for (const auto& [slot, note] : notes)
            putNote(slot, note);
        context.workspace.showSide(PatternSide::automation);
        settle();
    }

    void putNote(SlotPosition slot, const AutomationNote& note)
    {
        REQUIRE(context.editor.apply(setAutomationNote(context.workspace.shownPlace(), slot, note)).ok());
        settle();
    }
    const GlideLines& lines() const { return grid.shownPicture().glideLines; }
};

AutomationNote changing(ControlChanges changes, bool glide = false)
{
    return {.changes = std::move(changes), .glide = glide};
}
AutomationNote gliding(ControlChanges changes)
{
    return changing(std::move(changes), true);
}

bool areSame(const GlideLines& lines, const GlideLines& expected)
{
    return std::ranges::is_permutation(lines, expected);
}

SlotGrid endingAt(int step)
{
    SlotGrid slots;
    slots.at({0, step}) = PatternBreak{};
    return slots;
}
} // namespace

TEST_CASE("a line leads to each automation note with Glide from what its controls slide from")
{
    struct Case {
        const char* what;
        Automation notes;
        GlideLines lines;
    };
    const std::vector<Case> cases{
        {"the last note before it that changes the same control",
         {{{0, 0}, changing({{"instrument.1.cutoff", 100.0}})},
          {{0, 4}, changing({{"instrument.1.cutoff", 400.0}})},
          {{0, 8}, changing({{"instrument.1.resonance", 40.0}})},
          {{0, 12}, gliding({{"instrument.1.cutoff", 900.0}})}},
         {{SlotPosition{0, 4}, {0, 12}}}},
        {"without Glide, none",
         {{{0, 4}, changing({{"instrument.1.cutoff", 400.0}})}, {{0, 12}, changing({{"instrument.1.cutoff", 900.0}})}},
         {}},
        {"a note on another track, also in another row",
         {{{9, 12}, changing({{"track.3.volume", 40.0}})}, {{2, 13}, gliding({{"track.3.volume", 80.0}})}},
         {{SlotPosition{9, 12}, {2, 13}}}},
        {"one line for all that comes from the same note",
         {{{1, 2}, changing({{"instrument.1.cutoff", 400.0}, {"master.volume", 20.0}})},
          {{1, 9}, gliding({{"instrument.1.cutoff", 900.0}, {"master.volume", 90.0}})}},
         {{SlotPosition{1, 2}, {1, 9}}}},
        {"one line for each note that something comes from",
         {{{1, 2}, changing({{"instrument.1.cutoff", 400.0}})},
          {{3, 5}, changing({{"master.volume", 20.0}})},
          {{1, 9}, gliding({{"instrument.1.cutoff", 900.0}, {"master.volume", 90.0}, {"track.1.volume", 10.0}})}},
         {{SlotPosition{1, 2}, {1, 9}}, {SlotPosition{3, 5}, {1, 9}}, {std::nullopt, {1, 9}}}},
        {"from one note with Glide to the next",
         {{{1, 2}, gliding({{"instrument.1.cutoff", 400.0}})}, {{1, 9}, gliding({{"instrument.1.cutoff", 900.0}})}},
         {{std::nullopt, {1, 2}}, {SlotPosition{1, 2}, {1, 9}}}},
        {"what changes an oscillator that is off is never heard, so it has none",
         {{{1, 2}, changing({{"instrument.1.oscillator.3.tune", 2.0}})},
          {{1, 9}, gliding({{"instrument.1.oscillator.3.tune", 7.0}})}},
         {}},
        {"what never slides has none",
         {{{1, 2}, changing({{"instrument.1.waveform", saw}, {"track.1.mute", on}, {"track.2.solo", on}})},
          {{1, 9}, gliding({{"instrument.1.waveform", hiss}, {"track.1.mute", off}, {"track.2.solo", off}})}},
         {}},
        {"a note that changes nothing yet has none", {{{1, 9}, gliding({})}}, {}},
    };
    for (const auto& [what, notes, expected] : cases) {
        CAPTURE(what);
        const GlideGrid t{notes};
        CHECK(areSame(t.lines(), expected));
    }
}

TEST_CASE("what comes after the end of the pattern never plays, so no line leads there")
{
    const Automation notes{{{0, 4}, changing({{"instrument.1.cutoff", 400.0}})},
                           {{0, 12}, gliding({{"instrument.1.cutoff", 900.0}})}};
    CHECK(GlideGrid{notes, endingAt(12)}.lines().empty());
    CHECK(GlideGrid{notes, endingAt(13)}.lines().size() == 1);
}

TEST_CASE("a slide from an earlier column begins at the left edge")
{
    GlideGrid t{{{{0, 4}, changing({{"instrument.1.cutoff", 400.0}})}}};
    REQUIRE(t.context.workspace.change(copyColumn(0)));
    t.context.workspace.showPlace(1);
    t.settle();
    REQUIRE(t.context.workspace.shownPlace() == 1);
    REQUIRE(t.context.workspace.change(clearAutomation(1, SlotRect::single({0, 4}))));
    t.putNote({2, 6}, gliding({{"instrument.1.cutoff", 900.0}}));
    CHECK(t.lines() == GlideLines{{std::nullopt, {2, 6}}});
    t.context.workspace.showPlace(0);
    t.settle();
    CHECK(t.lines().empty());
}

TEST_CASE("the lines follow an edit and Undo, and go with the other side")
{
    GlideGrid t{{{{0, 4}, changing({{"instrument.1.cutoff", 400.0}})},
                 {{0, 12}, gliding({{"instrument.1.cutoff", 900.0}})}}};
    REQUIRE(t.lines().size() == 1);
    REQUIRE(t.context.workspace.change(setGlideOfAutomation(0, SlotRect::single({0, 12}), false)));
    t.settle();
    CHECK(t.lines().empty());
    t.context.workspace.undo();
    t.settle();
    CHECK(t.lines() == GlideLines{{SlotPosition{0, 4}, {0, 12}}});
    t.context.workspace.showSide(PatternSide::notes);
    t.settle();
    CHECK(t.lines().empty());
}

TEST_CASE("a drag shows the lines as they will be after it")
{
    GlideGrid t{{{{0, 4}, changing({{"instrument.1.cutoff", 400.0}})},
                 {{0, 12}, gliding({{"instrument.1.cutoff", 900.0}})}}};
    t.finger.press(t.centreOf({0, 4}));
    t.finger.dragTo(t.centreOf({3, 7}));
    CHECK(t.lines() == GlideLines{{SlotPosition{3, 7}, {0, 12}}});
    t.finger.dragTo(t.centreOf({3, 14}));
    CHECK(t.lines() == GlideLines{{std::nullopt, {0, 12}}});
    t.finger.release();
    t.settle();
    CHECK(t.lines() == GlideLines{{std::nullopt, {0, 12}}});
}

TEST_CASE("the lines of a drag are worked out again only when the column would be another one after it")
{
    GlideGrid t{
        {{{0, 4}, changing({{"instrument.1.cutoff", 400.0}})}, {{0, 12}, gliding({{"instrument.1.cutoff", 900.0}})}}};
    const auto before = t.context.editor.snapshot();
    const std::vector<InstrumentSound> sounds(before->instruments.begin(), before->instruments.end());
    grid::GlideLinesOfDrag lines;
    const auto linesAt = [&](SlotPosition landing) {
        Song after = *before; // A new one each time, as during a drag.
        REQUIRE(moveAutomation(0, SlotRect::single({0, 4}), {.tracks = landing.track, .steps = landing.step - 4})
                    .change(after)
                    .ok());
        const Column& column = after.order.front();
        return lines.of(before, after, sounds, 0, {slotsOf(after, column), automationOf(after, column)});
    };
    for (int refresh = 0; refresh < 3; ++refresh)
        CHECK(linesAt({3, 7}) == GlideLines{{SlotPosition{3, 7}, {0, 12}}});
    CHECK(lines.timesWorkedOut() == 1);
    CHECK(linesAt({5, 9}) == GlideLines{{SlotPosition{5, 9}, {0, 12}}});
    CHECK(linesAt({3, 7}) == GlideLines{{SlotPosition{3, 7}, {0, 12}}});
    CHECK(lines.timesWorkedOut() == 3);
}

TEST_CASE("another song that opens brings its own lines")
{
    const Automation notes{{{0, 4}, changing({{"instrument.1.cutoff", 400.0}})},
                           {{0, 12}, gliding({{"instrument.1.cutoff", 900.0}})}};
    GlideGrid t{notes};
    REQUIRE(t.lines().size() == 1);
    Song other = t.context.editor.song();
    REQUIRE(moveAutomation(0, SlotRect::single({0, 4}), {.tracks = 2, .steps = 1}).change(other).ok());
    const auto open = [&](const Song& song) {
        REQUIRE(t.context.workspace.openSong(song).ok());
        t.context.workspace.showSide(PatternSide::automation); // Each song begins with its notes.
        t.settle();
    };
    open(other);
    CHECK(t.lines() == GlideLines{{SlotPosition{2, 5}, {0, 12}}});
    open(songWithFourPatterns());
    CHECK(t.lines().empty());
}

TEST_CASE("a line goes along the track of the first note, and changes the track just before the second one")
{
    const grid::GridLayout layout{juce::Rectangle{0, 0, grid::GridLayout::wholeWidth, grid::GridLayout::wholeHeight}};
    const auto slot = [&](SlotPosition at) { return layout.slot(at); };
    const auto along = [&](const GlideLine& line) { return partsOf(layout, line).getBounds(); };

    const auto straight = along({SlotPosition{2, 4}, {2, 9}});
    CHECK(straight.getHeight() == doctest::Approx(5));
    CHECK(slot({2, 4}).contains(straight.getTopLeft()));
    CHECK(slot({2, 9}).contains(straight.getBottomRight()));
    CHECK(along({std::nullopt, {2, 9}}).getX() == layout.allSlots().getX());
    CHECK(along({std::nullopt, {2, 0}}).isEmpty());

    for (const int other : {0, 5}) { // Above it and below, also in another row.
        CAPTURE(other);
        const auto parts = partsOf(layout, {SlotPosition{other, 4}, {2, 9}});
        const auto isOnLine = [&](SlotPosition at) {
            const auto middle = slot(at).getCentre().withY(slot(at).getBottom() - 10.5f);
            return parts.containsPoint(middle);
        };
        CHECK(isOnLine({other, 5}));
        CHECK(isOnLine({other, 8}));
        CHECK_FALSE(isOnLine({other, 9}));
        CHECK_FALSE(isOnLine({2, 8}));
        for (const int track : {1, 3, 4})
            CHECK(parts.containsPoint({slot({2, 9}).getX(), slot({track, 0}).getCentreY()}) ==
                  (track > std::min(other, 2) && track < std::max(other, 2)));
    }
}

TEST_CASE("the lines lie under the automation notes, and only what changes is drawn again")
{
    const Automation notes{{{0, 4}, changing({{"instrument.1.cutoff", 400.0}, {"master.volume", 10.0}})},
                           {{0, 8}, changing({{"track.1.volume", 40.0}})},
                           {{5, 6}, changing({{"instrument.1.resonance", 40.0}})},
                           {{0, 12}, gliding({{"instrument.1.cutoff", 900.0}, {"instrument.1.resonance", 80.0}})}};
    const GlideGrid t{notes};
    const auto with = t.grid.shownPicture();
    REQUIRE(with.glideLines.size() == 2);
    auto without = with;
    without.glideLines.clear();
    const auto drawn = drawGrid(with), plain = drawGrid(without);
    keepToLookAt(drawGrid(with, 2.0f), "glide lines");
    const auto differsAt = [&](SlotPosition at) {
        const auto slot = t.grid.slotPlaces().slot(at);
        const auto point = slot.getCentre().withY(slot.getBottom() - 10.5f).toInt();
        return drawn.getPixelAt(point.x, point.y) != plain.getPixelAt(point.x, point.y);
    };
    CHECK(differsAt({0, 6}));
    CHECK_FALSE(differsAt({0, 8})); // Under a note that has nothing to do with it.
    CHECK_FALSE(differsAt({0, 4}));
    CHECK_FALSE(differsAt({0, 12}));
    CHECK_FALSE(differsAt({0, 13}));

    auto fromElsewhere = with; // As when its first note goes to another track or another step.
    fromElsewhere.glideLines.front().from = SlotPosition{3, 2};
    auto fromTheEdge = with;
    fromTheEdge.glideLines.front().from.reset();
    for (const auto& [before, after] : {std::pair{with, without},
                                        {without, with},
                                        {with, fromElsewhere},
                                        {fromElsewhere, with},
                                        {with, fromTheEdge},
                                        {fromTheEdge, fromElsewhere}}) {
        auto image = drawGrid(before);
        redrawChanges(image, before, after);
        CHECK(largestDifference(image, drawGrid(after)) <= 1); // Clipping can round a soft edge differently.
    }
}
