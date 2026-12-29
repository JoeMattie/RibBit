#include "../Contrast.h"
#include "../OtherSkin.h"
#include "Drawing.h"
#include "ExamplePatterns.h"
#include "TestGrid.h"
#include "grid/SlotMarks.h"
#include "look/Skins.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <vector>

using namespace iconsequence;
using grid::GridPicture;

namespace {
constexpr std::array everyScale{1.0f, 0.75f, 2.0f}; // 0.75 is the smallest window, 960 x 600.
constexpr std::array corners{SlotPosition{0, 0}, SlotPosition{0, 31}, SlotPosition{test::lastSlot.track, 0},
                             test::lastSlot};
constexpr SlotPosition middle{3, 9};

const grid::GridLayout places{layout::areaBounds().grid.withZeroOrigin()};

// The grid with some room around it, as on the page.
struct GridOnPage : test::TestGrid {
    static constexpr int margin = look::size::gap;

    GridOnPage()
    {
        openPattern(test::fullPattern());
        const int height = grid.getHeight() + 2 * margin;
        page.setSize(grid.getWidth() + 2 * margin, (height + 3) / 4 * 4); // Whole pixels, also at three quarters.
        grid.setTopLeftPosition(margin, margin);
        page.addAndMakeVisible(grid);
        window.setSize(page.getWidth(), page.getHeight());
        window.addAndMakeVisible(page);
    }

    juce::Image draw(float scale = 1.0f) { return window.createComponentSnapshot(page.getBounds(), true, scale); }
    static juce::Rectangle<float> slot(SlotPosition position) { return places.slot(position) + offset; }

    static constexpr juce::Point<float> offset{margin, margin};
    juce::Component page, window;
};

int difference(juce::Colour a, juce::Colour b)
{
    return std::max({std::abs(a.getRed() - b.getRed()), std::abs(a.getGreen() - b.getGreen()),
                     std::abs(a.getBlue() - b.getBlue())});
}

// Takes the pixels that have this colour in one picture, and gives the middle one of what another picture shows there.
juce::Colour shownInstead(juce::Colour colour, const juce::Image& picture, const juce::Image& other,
                          juce::Rectangle<int> area)
{
    std::vector<juce::Colour> shown;
    for (int y = area.getY(); y < area.getBottom(); ++y)
        for (int x = area.getX(); x < area.getRight(); ++x)
            if (difference(picture.getPixelAt(x, y), colour) <= 2)
                shown.push_back(other.getPixelAt(x, y));
    REQUIRE_FALSE(shown.empty());
    const auto middleOne = shown.begin() + static_cast<std::ptrdiff_t>(shown.size() / 2);
    std::ranges::nth_element(shown, middleOne, {}, test::luminance);
    return *middleOne;
}

// Many instruments, so that the tests see their colours too.
InstrumentNumber instrumentFor(int pitch)
{
    return InstrumentNumber{1 + pitch % InstrumentNumber::highest};
}

constexpr float lipAtHalf = 3.5f, lipOfLoudest = 6.25f, lipOfStop = 2.675f; // From the spec.

// The face of a note or stop with this lip, without its edge.
juce::Rectangle<float> insideFace(SlotPosition position, float lip)
{
    const auto tile = places.slot(position).reduced(grid::noteMargin);
    return tile.reduced(3.5f, 0).withTop(tile.getBottom() - lip - 11.75f).withHeight(10.25f);
}

// Every pitch once, at half loudness and with a glide, and after each note its stop.
struct EveryNoteWithItsStop {
    explicit EveryNoteWithItsStop(float drawnScale) : scale{drawnScale}
    {
        GridPicture picture{.slots = {}, .cursor = {7, 0}, .selection = SlotRect::single({7, 0})};
        for (int pitch = Pitch::lowest; pitch <= Pitch::highest; ++pitch) {
            picture.slots.at(noteAt(pitch)) = Note{
                .pitch = Pitch{pitch}, .instrument = instrumentFor(pitch), .velocity = Velocity{64}, .glide = true};
            picture.slots.at(stopAt(pitch)) = Stop{};
        }
        image = test::drawGrid(picture, scale);
    }

    static SlotPosition noteAt(int pitch)
    {
        const auto index = pitch - Pitch::lowest;
        return {.track = index / 16, .step = 2 * (index % 16)};
    }
    static SlotPosition stopAt(int pitch) { return {.track = noteAt(pitch).track, .step = noteAt(pitch).step + 1}; }

    float scale;
    juce::Image image;
};

// In the middle of each side of a slot, the frame covers nothing of the note. A dark line follows, then green. The
// picture without the frame tells what lies under them, so each pixel can only have one colour, also where an edge runs
// through it.
void checkFrame(const juce::Image& withFrame, const juce::Image& without, SlotPosition position, float scale)
{
    constexpr float lineEnd = 1.25f, greenEnd = 4.0f; // In units, outwards from the tile.
    const auto tile = GridOnPage::slot(position).reduced(grid::noteMargin) * scale;
    for (const auto& [direction, edge] : {std::pair{juce::Point{0, -1}, tile.getY()},
                                          {juce::Point{0, 1}, tile.getBottom()},
                                          {juce::Point{-1, 0}, tile.getX()},
                                          {juce::Point{1, 0}, tile.getRight()}})
        for (const auto distance : {-0.75f, 0.625f, 2.625f}) { // In the border, in the dark line and in the green.
            const auto isUpright = direction.x == 0, isForwards = direction.x + direction.y > 0;
            const auto way = (isForwards ? distance : -distance) * scale;
            const auto number = static_cast<int>(std::floor(edge + way));
            const auto begin = static_cast<float>(number) - edge;
            const auto from = isForwards ? begin : -begin - 1.0f; // Where this pixel begins, outwards from the tile.
            const auto shareOf = [from](float first, float last) {
                return juce::jlimit(0.0f, 1.0f, std::min(from + 1.0f, last) - std::max(from, first));
            };
            const auto x = isUpright ? static_cast<int>(tile.getCentreX()) : number;
            const auto y = isUpright ? number : static_cast<int>(tile.getCentreY());
            const auto wanted = without.getPixelAt(x, y)
                                    .interpolatedWith(look::colour::page, shareOf(0, greenEnd * scale))
                                    .interpolatedWith(look::colour::active, shareOf(lineEnd * scale, greenEnd * scale));
            const auto shown = withFrame.getPixelAt(x, y);
            CAPTURE(scale);
            CAPTURE(position.track);
            CAPTURE(position.step);
            CAPTURE(direction.x);
            CAPTURE(direction.y);
            CAPTURE(distance);
            CAPTURE(wanted.toDisplayString(false).toStdString());
            CAPTURE(shown.toDisplayString(false).toStdString());
            // Windows draws an edge at the nearest eighth of a pixel, so its share can be a 16th too large or small.
            // Where 5/16 and 1/16 of green are right, its pictures have 3/8 and none, which is 13 and 11 away. The
            // space between two slots is 15 away from the dark line.
            CHECK(difference(shown, wanted) <= 14);
        }
}
} // namespace

TEST_CASE("a note is filled with the colour for its pitch, and its border has the instrument's")
{
    GridPicture picture{.slots = {}, .cursor = {7, 0}, .selection = SlotRect::single({7, 0})};
    for (const auto number : {1, 12, 23, 34, 67, 99})
        for (const auto pitch : {Pitch::lowest, 77, 78, Pitch::highest})
            for (const auto track : {0, 5}) { // Any instrument can be on any track.
                picture.slots.at({track, 10}) = Note{.pitch = Pitch{pitch}, .instrument = InstrumentNumber{number}};
                const auto image = test::drawGrid(picture);
                const auto slot = places.slot({track, 10});
                const auto at = [&](float x, float up) {
                    const auto point = slot.getBottomLeft() + juce::Point{x, -up};
                    return image.getPixelAt(static_cast<int>(point.x), static_cast<int>(point.y));
                };
                const auto border = look::instrumentColour(number), fill = look::noteFill(Pitch{pitch});
                CHECK(difference(at(6.0f, 12.0f), fill) <= 2);                      // Left of the name.
                CHECK(difference(at(slot.getWidth() / 2, 5.5f), border) <= 20);     // The lip.
                CHECK(difference(at(2.0f, 14.0f), border) <= 2);
                CHECK(difference(at(slot.getWidth() - 3.0f, 14.0f), border) <= 2);
            }
}

TEST_CASE("with the instrument in the notes, a note and its tail are filled with the mixed colour")
{
    const test::SkinForATest skin{look::withInstrumentInNotes({}, true)};
    constexpr SlotPosition place{3, 9};
    constexpr float scale = 4.0f;
    for (const auto instrumentColour : {juce::Colours::orange, juce::Colours::blue})
        for (const auto pitch : {40, 88}) {
            CAPTURE(pitch);
            GridPicture picture{.slots = {}, .cursor = {7, 0}, .selection = SlotRect::single({7, 0})};
            picture.slots.at(place) = Note{.pitch = Pitch{pitch}, .instrument = InstrumentNumber{2}};
            picture.instrumentColours[1] = instrumentColour;
            Song song;
            song.instruments.assign(2, {.name = "Held", .controls = {{"sustain", 100.0}}});
            picture.tails = grid::TailsOnScreen{}.of(picture.slots, std::make_shared<const Song>(song));
            const auto image = test::drawGrid(picture, scale);
            const auto fill = look::noteFill(Pitch{pitch}, instrumentColour);
            CHECK(difference(fill, look::noteFill(Pitch{pitch})) > 10);
            const auto colourAt = [&](juce::Point<float> point) {
                return image.getPixelAt(static_cast<int>(point.x * scale), static_cast<int>(point.y * scale));
            };
            CHECK(difference(colourAt(places.slot(place).getBottomLeft() + juce::Point{6.0f, -12.0f}), fill) <= 2);
            const auto tail = places.slot({place.track, place.step + 2}).reduced(1.0f);
            CHECK(difference(colourAt({tail.getCentreX(), tail.getY() + 11.5f}), fill) <= 2);
        }
}

TEST_CASE("all marks on a note and on its stop are white, with nothing darker than the fill around them")
{
    const auto isDarker = [](juce::Colour colour, juce::Colour fill) {
        return colour.getRed() < fill.getRed() - 2 || colour.getGreen() < fill.getGreen() - 2 ||
               colour.getBlue() < fill.getBlue() - 2;
    };
    constexpr float scale = 2.0f;
    const EveryNoteWithItsStop all{scale};
    for (int pitch = Pitch::lowest; pitch <= Pitch::highest; ++pitch) {
        CAPTURE(pitch);
        const auto ofNote = look::noteFill(Pitch{pitch});
        const juce::Colour ofStop{98, 106, 118};
        const auto note = insideFace(all.noteAt(pitch), lipAtHalf);
        const std::array parts{std::pair{note.withTrimmedRight(8.0f), ofNote},
                               std::pair{note.withTrimmedLeft(note.getWidth() - 8.0f), ofNote},
                               std::pair{insideFace(all.stopAt(pitch), lipOfStop), ofStop}};
        for (size_t part = 0; part < parts.size(); ++part) {
            CAPTURE(part); // The name, the glide sign and the square of the stop.
            const auto& [area, fill] = parts[part];
            // Each system draws the edges of letters in its own way, so thin ones may not get quite as white.
            const auto halfwayToWhite = fill.interpolatedWith(juce::Colours::white, 0.5f);
            const auto pixels = (area * scale).toNearestInt();
            int whitePixels = 0, darkerPixels = 0;
            for (int y = pixels.getY(); y < pixels.getBottom(); ++y)
                for (int x = pixels.getX(); x < pixels.getRight(); ++x) {
                    const auto colour = all.image.getPixelAt(x, y);
                    whitePixels += isDarker(colour, halfwayToWhite) ? 0 : 1;
                    darkerPixels += isDarker(colour, fill) ? 1 : 0;
                }
            CHECK(whitePixels > 0);
            CHECK(darkerPixels == 0); // So there is no outline and no shadow.
        }
    }
}

TEST_CASE("after the end of the pattern, the names can still be read, as far as the light of the notes allows")
{
    constexpr float scale = 2.0f;
    constexpr int firstStep = 10, steps = stepCount - firstStep;
    const auto placeOf = [](int pitch) {
        const auto index = pitch - Pitch::lowest;
        return SlotPosition{.track = index / steps, .step = firstStep + index % steps};
    };
    GridPicture picture{.slots = {}, .cursor = {7, 0}, .selection = SlotRect::single({7, 0})};
    for (int pitch = Pitch::lowest; pitch <= Pitch::highest; ++pitch)
        picture.slots.at(placeOf(pitch)) = Note{.pitch = Pitch{pitch}, .instrument = instrumentFor(pitch)};
    const auto played = test::drawGrid(picture, scale);
    picture.slots.at({7, firstStep - 1}) = PatternBreak{};
    const auto neverPlayed = test::drawGrid(picture, scale);

    for (int pitch = Pitch::lowest; pitch <= Pitch::highest; ++pitch) {
        CAPTURE(pitch);
        const auto inside = (insideFace(placeOf(pitch), lipOfLoudest) * scale).toNearestInt();
        const auto text = shownInstead(look::colour::textOnNote, played, neverPlayed, inside);
        const auto playedFill = look::noteFill(Pitch{pitch});
        const auto fill = shownInstead(playedFill, played, neverPlayed, inside);
        const auto isEasyToSee = test::contrast(look::colour::textOnNote, playedFill) >= 3.0; // Up to B-2.
        CHECK(test::contrast(text, fill) >= (isEasyToSee ? 1.9 : 1.15));
    }
}

TEST_CASE("the border touches the fill, without a dark line between them")
{
    const auto isBetween = [](int value, int fill, int border, int glass, int lightBorder) {
        return value >= std::min(fill, border) - 3 && value <= std::max(glass, lightBorder) + 3;
    };
    GridPicture picture{.slots = test::fullPattern(), .cursor = {7, 0}, .selection = SlotRect::single({7, 0})};
    for (const auto scale : everyScale) {
        const auto image = test::drawGrid(picture, scale);
        for (int step = 0; step < stepCount; ++step) {
            CAPTURE(scale);
            CAPTURE(step);
            const auto& note = std::get<Note>(picture.slots.at({5, step}));
            if (note.glide || grid::noteName(note.pitch).containsChar('#'))
                continue; // The other names have a hyphen in the middle, and nothing above it.
            const auto border = look::instrumentColour(note.instrument.value());
            const auto light = border.interpolatedWith(juce::Colours::white, 0.25f); // At the very top.
            const auto fill = look::noteFill(note.pitch);
            const auto glass = fill.interpolatedWith(juce::Colours::white, 0.46f); // Also at the top.
            const auto slot = places.slot({5, step});
            const auto x = static_cast<int>(slot.getCentreX() * scale);
            const auto lip = 0.75f + 5.5f * static_cast<float>(note.velocity.value() - 1) / 126.0f;
            const auto top = slot.getBottom() - grid::noteMargin - lip - 14.75f; // Of the key.
            const auto lastY = static_cast<int>((top + 6.0f) * scale);
            for (auto y = static_cast<int>(std::ceil(top * scale + 1.0f)); y <= lastY; ++y) {
                const auto pixel = image.getPixelAt(x, y);
                CAPTURE(y);
                CHECK(isBetween(pixel.getRed(), fill.getRed(), border.getRed(), glass.getRed(), light.getRed()));
                CHECK(isBetween(pixel.getGreen(), fill.getGreen(), border.getGreen(), glass.getGreen(),
                                light.getGreen()));
                CHECK(isBetween(pixel.getBlue(), fill.getBlue(), border.getBlue(), glass.getBlue(), light.getBlue()));
            }
        }
    }
}

TEST_CASE("a selected note keeps its border, with a dark line around it and a green frame outside the slot")
{
    GridOnPage t;
    auto loud = test::fullPattern(); // Then every note fills its slot up to the frame.
    for (auto& track : loud.slots)
        for (auto& slot : track)
            std::get<Note>(slot).velocity = Velocity{Velocity::highest};
    t.openPattern(loud);
    // The line covers the dark part of the frame at the first step.
    t.context.toggles.setPlayheadStyle(PlayheadStyle::dash);
    constexpr SlotPosition farAway{8, 16};
    for (const auto scale : everyScale) {
        t.context.workspace.select(SlotRect::single(farAway));
        const auto without = t.draw(scale);
        t.context.workspace.select(SlotRect::single(middle));
        checkFrame(t.draw(scale), without, middle, scale);
        for (const auto corner : corners) {
            t.context.workspace.select(SlotRect::single(corner));
            checkFrame(t.draw(scale), without, corner, scale);
        }
    }
}

TEST_CASE("a frame that leaves the edge of the grid leaves nothing behind")
{
    GridOnPage t;
    t.context.workspace.select(SlotRect::single(middle));
    const auto before = t.draw();
    t.page.setBufferedToImage(true); // Which draws only what asks for it again, like a window.
    t.draw();
    for (const auto corner : corners) {
        t.context.workspace.select(SlotRect::single(corner));
        t.draw();
    }
    t.context.workspace.select(SlotRect::wholeGrid());
    t.draw();
    t.context.workspace.select(SlotRect::single(middle));
    CHECK(test::largestDifference(before, t.draw()) <= 8); // Clipping can round a soft edge differently.
}

TEST_CASE("on a silent track, a stop and an empty slot fade to half their strength in their whole slot")
{
    GridPicture picture{.slots = {}, .cursor = {7, 0}, .selection = SlotRect::single({7, 0})};
    picture.slots.at({2, 1}) = Stop{};
    picture.slots.at({2, 5}) = Stop{};
    const auto plain = test::drawGrid(picture);
    picture.isSilent[2] = true;
    const auto silent = test::drawGrid(picture);
    const auto half = test::atHalfStrength(plain);
    for (const auto step : {0, 1, 2, 4, 5, 6}) {
        const auto slot = places.slot({2, step}).toNearestInt();
        CHECK(test::largestDifference(half.getClippedImage(slot), silent.getClippedImage(slot)) <= 2); // From rounding.
        CHECK(test::largestDifference(plain.getClippedImage(slot), silent.getClippedImage(slot)) > 2);
    }
}

TEST_CASE("the sign of a silent track leaves room for the playhead on the first step")
{
    constexpr float reachOfTheLine = 2.0f;
    GridPicture picture{.slots = {}, .cursor = {7, 9}, .selection = SlotRect::single({7, 9})};
    const auto plain = test::drawGrid(picture, 2.0f);
    picture.isSilent[2] = true;
    const auto silent = test::drawGrid(picture, 2.0f);
    const auto edge = places.trackLabel(2).removeFromRight(reachOfTheLine) * 2.0f;
    const auto area = edge.toNearestInt();
    CHECK(test::largestDifference(plain.getClippedImage(area), silent.getClippedImage(area)) == 0);
}

TEST_CASE("pictures of the note colours: a full pattern, a selected note close up, a drag, Clone and silent tracks")
{
    GridOnPage t;
    t.context.workspace.select(SlotRect::single({5, 18}));
    for (const auto& [scale, name] : {std::pair{0.75f, "notes-smallest"}, {1.0f, "notes-usual"}, {2.0f, "notes-sharp"}})
        test::keepToLookAt(t.draw(scale), name);

    std::vector<juce::Image> closeUps;
    for (const auto slot : {SlotPosition{5, 18}, test::lastSlot, SlotPosition{0, 0}}) {
        t.context.workspace.select(SlotRect::single(slot));
        const auto around = GridOnPage::slot(slot).expanded(100.0f, 45.0f).toNearestInt();
        closeUps.push_back(
            t.window.createComponentSnapshot(around.constrainedWithin(t.page.getLocalBounds()), true, 4.0f));
    }
    test::keepToLookAt(test::stacked(closeUps), "notes-selected-close-up");

    std::vector<juce::Image> drags;
    t.context.workspace.select({.track = 2, .step = 6, .tracks = 3, .steps = 3});
    drags.push_back(t.draw(1.5f));
    for (const auto action : {DragAction::move, DragAction::copy}) {
        t.context.workspace.setDragAction(action);
        t.finger.press(t.centreOf({3, 7}));
        t.finger.dragTo(t.centreOf({4, 17}));
        drags.push_back(t.draw(1.5f));
        t.type(juce::KeyPress{juce::KeyPress::escapeKey});
        t.finger.release();
    }
    test::keepToLookAt(test::stacked(drags), "notes-dragged");

    std::vector<juce::Image> copies;
    t.context.workspace.pressClone();
    for (const auto slot : {SlotPosition{2, 6}, SlotPosition{3, 16}}) { // Over the original, and elsewhere.
        t.finger.moveWithNothingPressed(t.centreOf(slot));
        copies.push_back(t.draw(1.5f));
    }
    t.context.workspace.cancelHalfDone();
    test::keepToLookAt(test::stacked(copies), "notes-cloned");

    REQUIRE(t.context.workspace.change(setMuted(2, true)));
    REQUIRE(t.context.workspace.change(setMuted(5, true)));
    t.settle();
    std::vector<juce::Image> silent;
    for (const auto scale : {1.0f, 0.75f})
        for (const auto cursor : {SlotPosition{2, 0}, SlotPosition{5, 3}}) {
            t.context.workspace.select(SlotRect::single(cursor));
            silent.push_back(t.draw(scale));
        }
    test::keepToLookAt(test::stacked({silent[0], silent[1]}), "notes-silent-usual");
    test::keepToLookAt(test::stacked({silent[2], silent[3]}), "notes-silent-smallest");
}
