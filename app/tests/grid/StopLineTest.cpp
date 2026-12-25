#include "Drawing.h"
#include "ExamplePatterns.h"
#include "TestGrid.h"
#include "grid/StopLines.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <vector>

using namespace iconsequence;
using grid::GridPicture;
using grid::StopLine;
using grid::stopLines;

namespace {
constexpr int track = 3;
const Note bass{.pitch = Pitch{50}, .instrument = InstrumentNumber{4}};
const Note lead{.pitch = Pitch{90}, .instrument = InstrumentNumber{7}};

const grid::GridLayout places{layout::areaBounds().grid.withZeroOrigin()};

struct InStep {
    int step;
    Slot slot;
};

SlotGrid onOneTrack(std::initializer_list<InStep> slots)
{
    SlotGrid grid;
    for (const auto& [step, slot] : slots)
        grid.at({track, step}) = slot;
    return grid;
}

StopLine line(int from, int to, const Note& note)
{
    return {{track, from}, {track, to}, note.pitch, note.instrument};
}

GridPicture pictureOf(const SlotGrid& slots)
{
    return {.slots = slots, .cursor = test::lastSlot, .selection = SlotRect::single(test::lastSlot)};
}

int difference(juce::Colour a, juce::Colour b)
{
    return std::max({std::abs(a.getRed() - b.getRed()), std::abs(a.getGreen() - b.getGreen()),
                     std::abs(a.getBlue() - b.getBlue())});
}

juce::Colour at(const juce::Image& image, juce::Point<float> point)
{
    return image.getPixelAt(static_cast<int>(point.x), static_cast<int>(point.y));
}

juce::Colour borderOf(const Note& note)
{
    return look::instrumentColour(note.instrument.value());
}

juce::Colour fillOf(const Note& note)
{
    return look::noteFill(note.pitch, borderOf(note));
}

// Where the line runs: at one height, however high the note stands.
juce::Point<float> middleOfLine(juce::Rectangle<float> slot)
{
    return {slot.getCentreX(), slot.getBottom() - 10.5f};
}

// What the grid shows after each change has to be what a fresh drawing of it shows.
struct WatchedGrid : test::SevenInstrumentGrid {
    juce::Image image = test::drawGrid(grid.shownPicture());
    GridPicture before = grid.shownPicture();

    void checkRedraw()
    {
        test::redrawChanges(image, before, grid.shownPicture());
        before = grid.shownPicture();
        // Clipping can round a soft edge differently.
        CHECK(test::largestDifference(image, test::drawGrid(before)) <= 8);
    }
    std::vector<StopLine> lines() const { return stopLines(grid.shownPicture().slots); }
};
} // namespace

TEST_CASE("a line runs from the last note before a stop to that stop")
{
    const auto glide = Note{.pitch = Pitch{64}, .instrument = InstrumentNumber{2}, .glide = true};
    CHECK(stopLines(onOneTrack({{2, bass}, {9, Stop{}}})) == std::vector{line(2, 9, bass)});
    CHECK(stopLines(onOneTrack({{2, bass}, {3, Stop{}}})) == std::vector{line(2, 3, bass)});
    CHECK(stopLines(onOneTrack({{0, bass}, {31, Stop{}}})) == std::vector{line(0, 31, bass)});
    CHECK(stopLines(onOneTrack({{2, bass}, {5, lead}, {9, Stop{}}})) == std::vector{line(5, 9, lead)});
    CHECK(stopLines(onOneTrack({{2, bass}, {5, glide}, {9, Stop{}}})) == std::vector{line(5, 9, glide)});
    CHECK(stopLines(onOneTrack({{2, bass}, {4, Stop{}}, {5, lead}, {9, Stop{}}})) ==
          std::vector{line(2, 4, bass), line(5, 9, lead)});
}

TEST_CASE("a note without a stop has no line, and a stop without a note has none either")
{
    CHECK(stopLines(SlotGrid{}).empty());
    CHECK(stopLines(onOneTrack({{2, bass}, {5, lead}})).empty());
    CHECK(stopLines(onOneTrack({{4, Stop{}}, {5, lead}})).empty());
    CHECK(stopLines(onOneTrack({{2, bass}, {4, Stop{}}, {6, Stop{}}})) == std::vector{line(2, 4, bass)});

    auto pattern = onOneTrack({{2, bass}});
    pattern.at({track + 1, 6}) = Stop{};
    CHECK(stopLines(pattern).empty());
}

TEST_CASE("no line crosses the end of the pattern")
{
    for (const auto trackWithTheEnd : {track, 0, 7}) {
        CAPTURE(trackWithTheEnd);
        auto pattern = onOneTrack({{2, bass}, {4, Stop{}}, {5, lead}, {9, Stop{}}, {12, bass}, {15, Stop{}}});
        pattern.at({trackWithTheEnd, 7}) = PatternBreak{};
        CHECK(stopLines(pattern) == std::vector{line(2, 4, bass), line(12, 15, bass)});
    }

    // The second END is not the end of the pattern, but it lies in the way on this track.
    CHECK(stopLines(onOneTrack({{1, PatternBreak{}}, {2, bass}, {4, PatternBreak{}}, {6, Stop{}}})).empty());

    auto noteAndEndTogether = onOneTrack({{5, lead}, {9, Stop{}}});
    noteAndEndTogether.at({0, 5}) = PatternBreak{};
    CHECK(stopLines(noteAndEndTogether) == std::vector{line(5, 9, lead)}); // Both after the end.
    auto stopAndEndTogether = onOneTrack({{5, lead}, {9, Stop{}}});
    stopAndEndTogether.at({0, 9}) = PatternBreak{};
    CHECK(stopLines(stopAndEndTogether).empty());
}

TEST_CASE("the line and the stop have the colours of the note, without its name")
{
    constexpr float scale = 4.0f;
    for (const auto& note : {bass, lead}) {
        const auto image = test::drawGrid(pictureOf(onOneTrack({{2, note}, {6, Stop{}}})), scale);
        const auto shown = [&](juce::Point<float> point) { return at(image, point * scale); };
        for (const auto step : {3, 4, 5}) {
            CAPTURE(step);
            const auto middle = middleOfLine(places.slot({track, step}));
            for (const auto beside : {-1.5f, 0.0f, 1.5f})
                CHECK(difference(shown(middle.translated(0, beside)), fillOf(note)) <= 2);
            for (const auto beside : {-2.25f, 2.25f})
                CHECK(difference(shown(middle.translated(0, beside)), borderOf(note)) <= 2);
            for (const auto beside : {-3.25f, 3.25f})
                CHECK(difference(shown(middle.translated(0, beside)), borderOf(note)) > 30); // Still empty.
        }

        const auto stop = places.slot({track, 6}).reduced(1.0f);
        constexpr float lip = 2.675f, faceHeight = 14.625f;
        const auto face = stop.reduced(2.0f, 0).withTop(stop.getBottom() - lip - faceHeight).withHeight(faceHeight);
        CHECK(difference(shown(face.getCentre()), look::colour::textOnNote) <= 2);
        CHECK(difference(shown({stop.getX() + 1.0f, face.getCentreY()}), borderOf(note)) <= 2);
        const auto square = juce::Rectangle{9.0f, 9.0f}.withCentre(face.getCentre());
        const auto inside = face.reduced(1.5f);
        for (auto y = inside.getY(); y < inside.getBottom(); y += 0.5f)
            for (auto x = inside.getX(); x < inside.getRight(); x += 0.5f)
                if (!square.contains(x, y))
                    CHECK(difference(shown({x, y}), fillOf(note)) <= 2);
    }
}

TEST_CASE("the line has no gap at the note or at the stop, at every size, also when they lie side by side")
{
    auto quiet = lead; // On a loud note, a shine reaches the line.
    quiet.velocity = Velocity{20};
    for (const auto scale : {1.0f, 0.75f, 1.25f, 2.0f})
        for (const auto lastStep : {3, 7}) {
            CAPTURE(scale);
            CAPTURE(lastStep);
            const auto image = test::drawGrid(pictureOf(onOneTrack({{2, quiet}, {lastStep, Stop{}}})), scale);
            const auto from = places.slot({track, 2}), to = places.slot({track, lastStep});
            const auto y = middleOfLine(from).y * scale;
            for (auto x = (from.getRight() - 3.0f) * scale; x < (to.getX() + 3.0f) * scale; ++x) {
                const auto colour = at(image, {x, y});
                const auto isBetween = [](int value, int one, int other) {
                    return value >= std::min(one, other) - 3 && value <= std::max(one, other) + 3;
                };
                CHECK(isBetween(colour.getRed(), fillOf(lead).getRed(), borderOf(lead).getRed()));
                CHECK(isBetween(colour.getGreen(), fillOf(lead).getGreen(), borderOf(lead).getGreen()));
                CHECK(isBetween(colour.getBlue(), fillOf(lead).getBlue(), borderOf(lead).getBlue()));
            }
        }
}

TEST_CASE("a stop some steps after its note and one right beside it are low but not flat, and a line leads to both")
{
    constexpr float scale = 4.0f, gap = 2.0f, lip = 2.675f, faceAndTop = 14.625f + 1.5f;
    constexpr int noteStep = 2;
    for (const auto& [stopStep, name] : {std::pair{6, "stop-some-steps-later"}, {3, "stop-beside-its-note"}}) {
        CAPTURE(name);
        GridPicture picture = pictureOf({});
        for (const auto& [row, velocity] : {std::pair{0, 127}, {1, 64}, {2, 1}}) {
            auto note = bass;
            note.velocity = Velocity{velocity};
            picture.slots.at({row, noteStep}) = note;
            picture.slots.at({row, stopStep}) = Stop{};
        }
        const auto image = test::drawGrid(picture, scale);
        const auto shown = [&](juce::Point<float> point) { return at(image, point * scale); };
        for (const auto row : {0, 1, 2}) {
            CAPTURE(row);
            // Between the tiles nothing else is drawn, so there the line can be seen as a whole.
            const auto stop = places.slot({row, stopStep}).reduced(1.0f);
            const auto beforeStop = juce::Point{stop.getX() - gap / 2, middleOfLine(stop.expanded(1.0f)).y};
            const auto afterNote = beforeStop.withX(places.slot({row, noteStep}).getRight());
            for (const auto between : {afterNote, beforeStop}) {
                CHECK(difference(shown(between), fillOf(bass)) <= 2);
                for (const auto beside : {-2.25f, 2.25f})
                    CHECK(difference(shown(between.translated(0, beside)), borderOf(bass)) <= 2);
            }
            // The stop has the same height after every note.
            const auto top = stop.getBottom() - lip - faceAndTop, middle = stop.getCentreX() + 9.0f;
            const auto emptySlot = shown({middle, places.slot({row + 4, stopStep}).getY() + 2.0f});
            CHECK(difference(shown({middle, top - 0.4f}), emptySlot) <= 2);
            CHECK(difference(shown({middle, top + 0.4f}), emptySlot) > 30);
            CHECK(difference(shown({middle, stop.getBottom() - lip + 0.4f}), borderOf(bass)) <= 24); // The lip.
            CHECK(difference(shown({middle, stop.getBottom() - lip - 0.4f}), fillOf(bass)) <= 2);
        }
        const auto part = places.slots(SlotRect::spanning({0, 1}, {2, 7}));
        test::keepToLookAt(image.getClippedImage((part * scale).getSmallestIntegerContainer()), name);
    }
}

TEST_CASE("a stop that ends no note is grey, also after another stop and after the end of the pattern")
{
    const auto isGrey = [](const SlotGrid& pattern, int step) {
        const auto block = places.slot({track, step});
        const auto colour = at(test::drawGrid(pictureOf(pattern)), block.getTopLeft().translated(8.0f, 8.0f));
        return colour.getSaturationHSL() < 0.25f;
    };
    CHECK(isGrey(onOneTrack({{5, Stop{}}}), 5));
    CHECK(isGrey(onOneTrack({{2, lead}, {5, Stop{}}, {8, Stop{}}}), 8));
    CHECK(isGrey(onOneTrack({{2, lead}, {5, PatternBreak{}}, {8, Stop{}}}), 8));
    CHECK_FALSE(isGrey(onOneTrack({{2, lead}, {5, Stop{}}, {8, Stop{}}}), 5));
}

TEST_CASE("the line follows every change at once, and nothing old stays behind")
{
    WatchedGrid t;
    t.openPattern(onOneTrack({{2, bass}, {20, Stop{}}}));
    t.checkRedraw();
    CHECK(t.lines() == std::vector{line(2, 20, bass)});

    t.put({track, 9}, lead); // A new note takes the stop over.
    t.checkRedraw();
    CHECK(t.lines() == std::vector{line(9, 20, lead)});

    t.context.workspace.undo();
    t.settle();
    t.checkRedraw();
    CHECK(t.lines() == std::vector{line(2, 20, bass)});
    t.context.workspace.redo();
    t.settle();
    t.checkRedraw();
    CHECK(t.lines() == std::vector{line(9, 20, lead)});

    t.put({track, 14}, Stop{}); // An earlier stop leaves the later one without a note.
    t.checkRedraw();
    CHECK(t.lines() == std::vector{line(9, 14, lead)});

    t.put({track, 9}, Empty{});
    t.checkRedraw();
    CHECK(t.lines() == std::vector{line(2, 14, bass)});

    t.put({6, 10}, PatternBreak{});
    t.checkRedraw();
    CHECK(t.lines().empty());
    t.put({6, 10}, Empty{});
    t.checkRedraw();

    t.put({track, 2}, lead); // Another pitch and another instrument.
    t.checkRedraw();
    CHECK(t.lines() == std::vector{line(2, 14, lead)});

    t.put({track, 2}, Empty{});
    t.checkRedraw();
    CHECK(t.lines().empty());
}

TEST_CASE("while a pitch is dragged, the line has the colour of the pitch that shows on the note")
{
    WatchedGrid t;
    t.openPattern(onOneTrack({{4, bass}, {12, Stop{}}}));
    t.checkRedraw();
    t.pressRight({track, 4});
    for (const auto up : {9.0f, 25.0f, 60.0f, -30.0f}) {
        t.finger.dragTo(t.centreOf({track, 4}) - juce::Point{0.0f, up});
        const auto shown = std::get<Note>(t.grid.shownPicture().slots.at({track, 4}));
        CHECK(shown.pitch != bass.pitch);
        CHECK(t.lines() == std::vector{line(4, 12, shown)});
        t.checkRedraw();
    }
    t.type(juce::KeyPress{juce::KeyPress::escapeKey});
    t.checkRedraw();
    CHECK(t.lines() == std::vector{line(4, 12, bass)});
    t.finger.release();
}

TEST_CASE("a carried stop and a dragged note show the line that the release will leave")
{
    WatchedGrid t;
    t.openPattern(onOneTrack({{4, bass}}));
    t.checkRedraw();
    t.pressRight({track, 4});
    for (const auto step : {7, 15, 11}) {
        t.finger.dragTo(t.centreOf({track, step}));
        t.checkRedraw();
        CHECK(t.lines() == std::vector{line(4, step, bass)});
    }
    t.finger.release();
    t.checkRedraw();
    CHECK(t.lines() == std::vector{line(4, 11, bass)});

    t.finger.held = juce::ModifierKeys::leftButtonModifier;
    t.finger.press(t.centreOf({track, 4}));
    t.finger.dragTo(t.centreOf({track, 8}));
    t.checkRedraw();
    CHECK(t.lines() == std::vector{line(8, 11, bass)});
    t.finger.dragTo(t.centreOf({track + 1, 8}));
    t.checkRedraw();
    CHECK(t.lines().empty());
    t.finger.release();
    t.checkRedraw();
}

TEST_CASE("a slot under a line is an empty slot for a click, a right click, a drag and a selection")
{
    const auto pattern = onOneTrack({{4, bass}, {12, Stop{}}});
    constexpr SlotPosition under{track, 8};
    test::SevenInstrumentGrid t;
    t.openPattern(pattern);

    t.tap(under);
    CHECK(t.context.workspace.cursor() == under);
    CHECK(t.slots() == pattern);

    t.drag(under, {track + 1, 10}); // There is nothing to move, so this draws a box.
    CHECK(t.context.workspace.selection() == SlotRect{.track = track, .step = 8, .tracks = 2, .steps = 3});
    CHECK(t.slots() == pattern);

    t.selectBox({track, 6}, {track + 1, 9});
    CHECK(t.context.workspace.selection() == SlotRect{.track = track, .step = 6, .tracks = 2, .steps = 4});
    CHECK(t.slots() == pattern);

    t.context.workspace.select(SlotRect::single({track, 4}));
    t.finger.held = juce::ModifierKeys::rightButtonModifier;
    t.tap(under); // Which puts a copy of the selected note there.
    CHECK(std::get<Note>(t.slots().at(under)) == bass);
    CHECK(stopLines(t.slots()) == std::vector{line(8, 12, bass)});
}

TEST_CASE("on a silent track, the line and the stop keep their colours")
{
    auto picture = pictureOf(onOneTrack({{2, lead}, {6, Stop{}}}));
    const auto plain = test::drawGrid(picture);
    picture.isSilent[track] = true;
    const auto silent = test::drawGrid(picture);
    const auto wholeLine =
        juce::Rectangle{4.0f * 39.0f, 4.0f}.withCentre(middleOfLine(places.slot({track, 4})));
    CHECK(test::largestDifference(plain.getClippedImage(wholeLine.toNearestInt()),
                                  silent.getClippedImage(wholeLine.toNearestInt())) == 0);
    const auto besideTheLine = places.slot({track, 4}).getCentre().translated(0, -8.0f);
    CHECK(difference(at(plain, besideTheLine), at(silent, besideTheLine)) > 10); // Hollow, as every empty slot there.
}

TEST_CASE("pictures of the lines: a full pattern, the smallest window, silent tracks, a selection and drags")
{
    auto picture = pictureOf(test::patternWithManyStops());
    picture.cursor = {1, 9};
    picture.selection = SlotRect::single(picture.cursor);
    for (const auto& [scale, name] : {std::pair{0.75f, "lines-smallest"}, {1.0f, "lines-usual"}, {2.0f, "lines-sharp"}})
        test::keepToLookAt(test::drawGrid(picture, scale), name);

    auto silent = picture;
    silent.isSilent[0] = silent.isSilent[1] = silent.isSilent[4] = true;
    auto selected = picture;
    selected.selection = {.track = 1, .step = 9, .tracks = 3, .steps = 8};
    selected.playheadStyle = PlayheadStyle::box;
    selected.playheadStep = 21;
    test::keepToLookAt(test::stacked({test::drawGrid(silent, 1.5f), test::drawGrid(selected, 1.5f)}),
                       "lines-silent-and-selected");
    test::keepToLookAt(test::drawGrid(silent, 0.75f), "lines-silent-smallest");

    test::TestGrid t;
    t.openPattern(test::patternWithManyStops());
    std::vector<juce::Image> drags;
    t.pressRight({0, 0});
    t.finger.dragTo(t.centreOf({0, 3}));
    drags.push_back(test::drawGrid(t.grid.shownPicture(), 1.5f));
    t.type(juce::KeyPress{juce::KeyPress::escapeKey});
    t.finger.release();
    t.finger.held = juce::ModifierKeys::leftButtonModifier;
    t.context.workspace.select({.track = 0, .step = 0, .tracks = 3, .steps = 8});
    t.finger.press(t.centreOf({0, 0}));
    t.finger.dragTo(t.centreOf({4, 11}));
    drags.push_back(test::drawGrid(t.grid.shownPicture(), 1.5f));
    t.finger.release();
    test::keepToLookAt(test::stacked(drags), "lines-dragged");
}
