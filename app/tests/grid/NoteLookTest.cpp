#include "../Contrast.h"
#include "Drawing.h"
#include "ExamplePatterns.h"
#include "TestGrid.h"
#include "grid/SlotMarks.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <vector>

using namespace iconsequence;
using grid::GridPicture;

namespace {
constexpr std::array everyScale{1.0f, 0.6f, 2.0f}; // 0.6 is the smallest window, 768 x 480.
constexpr std::array corners{SlotPosition{0, 0}, SlotPosition{0, 31}, SlotPosition{7, 0}, SlotPosition{7, 31}};
constexpr SlotPosition middle{3, 9};

const grid::GridLayout places{layout::areaBounds().grid.withZeroOrigin()};

// The grid with some room around it, as on the page.
struct GridOnPage : test::TestGrid {
    static constexpr int margin = look::size::gap;

    GridOnPage()
    {
        openPattern(test::fullPattern());
        page.setSize(grid.getWidth() + 2 * margin, grid.getHeight() + 2 * margin);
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

// The colours on the way from the middle of one side of the slot, just inside its note, to a point outside.
std::vector<juce::Colour> outwards(const juce::Image& image, juce::Rectangle<float> slot, juce::Point<int> direction,
                                   float scale)
{
    const auto way = direction.toFloat();
    const auto edge = slot.getCentre() + way * (slot.getWidth() / 2);
    const auto start = (edge - way * (grid::noteMargin + 2.5f)) * scale, end = (edge + way * 4.0f) * scale;
    std::vector<juce::Colour> colours;
    const auto pixels = juce::roundToInt(start.getDistanceFrom(end));
    for (int pixel = 0; pixel <= pixels; ++pixel) {
        const auto point = start + way * static_cast<float>(pixel);
        colours.push_back(image.getPixelAt(static_cast<int>(point.x), static_cast<int>(point.y)));
    }
    return colours;
}

int difference(juce::Colour a, juce::Colour b)
{
    return std::max({std::abs(a.getRed() - b.getRed()), std::abs(a.getGreen() - b.getGreen()),
                     std::abs(a.getBlue() - b.getBlue())});
}

int largestDifference(const juce::Image& a, const juce::Image& b)
{
    REQUIRE(a.getBounds() == b.getBounds());
    int largest = 0;
    for (int y = 0; y < a.getHeight(); ++y)
        for (int x = 0; x < a.getWidth(); ++x)
            largest = std::max(largest, difference(a.getPixelAt(x, y), b.getPixelAt(x, y)));
    return largest;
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

juce::Colour fillFor(int pitch)
{
    return look::noteFill(Pitch{pitch}, look::instrumentColour(instrumentFor(pitch).value()));
}

// The part of the face that has the text and the signs on it.
juce::Rectangle<float> insideFace(SlotPosition position)
{
    return places.slot(position).reduced(5.0f).withTrimmedBottom(5.0f);
}

// Every pitch once, at half loudness and with a glide, and after each note its stop.
struct EveryNoteWithItsStop {
    explicit EveryNoteWithItsStop(float drawnScale) : scale{drawnScale}
    {
        GridPicture picture{.pattern = {}, .cursor = {7, 0}, .selection = SlotRect::single({7, 0})};
        for (int pitch = Pitch::lowest; pitch <= Pitch::highest; ++pitch) {
            picture.pattern.at(noteAt(pitch)) = Note{.pitch = Pitch{pitch},
                                                     .instrument = instrumentFor(pitch),
                                                     .velocity = Velocity{64},
                                                     .glide = true};
            picture.pattern.at(stopAt(pitch)) = Stop{};
        }
        image = test::drawGrid(picture, scale);
    }

    static SlotPosition noteAt(int pitch)
    {
        const auto index = pitch - Pitch::lowest;
        return {.track = index / 16, .step = 2 * (index % 16)};
    }
    static SlotPosition stopAt(int pitch) { return {.track = noteAt(pitch).track, .step = noteAt(pitch).step + 1}; }

    static juce::Rectangle<float> inside(int pitch) { return insideFace(noteAt(pitch)); }
    static juce::Point<float> fullPartOfBar(int pitch) { return bar(pitch).getRelativePoint(0.25f, 0.5f); }
    static juce::Point<float> emptyPartOfBar(int pitch) { return bar(pitch).getRelativePoint(0.75f, 0.5f); }
    static juce::Rectangle<float> bar(int pitch) { return inside(pitch).removeFromBottom(2.75f); }

    juce::Colour colourAt(juce::Point<float> point) const
    {
        return image.getPixelAt(static_cast<int>(point.x * scale), static_cast<int>(point.y * scale));
    }

    float scale;
    juce::Image image;
};

// The edge of the note, then a dark line, then green. The upper edge is lighter than the sides, the lower one darker.
// In the smallest window the border and the green are between one and two pixels wide, so there each pixel may have a
// little of its neighbour. The dark line is only 0.75 pixels wide there and can lie on two pixels. So one of them has
// 3/8 or more of it, and the rest is border or green.
void checkFrame(const juce::Image& image, SlotPosition position, InstrumentNumber instrument, float scale)
{
    const auto side = look::instrumentColour(instrument.value()), green = look::colour::active;
    const auto top = side.interpolatedWith(juce::Colours::white, 0.2f);
    const auto bottom = side.interpolatedWith(juce::Colours::black, 0.47f);
    const auto isNear = [scale](juce::Colour wanted, int distance) {
        return [wanted, scale, distance](juce::Colour colour) {
            return difference(colour, wanted) <= (scale < 1 ? 60 : distance);
        };
    };
    for (const auto& [direction, edge, distance] : {std::tuple{juce::Point{0, -1}, top, 8},
                                                    {juce::Point{0, 1}, bottom, 8},
                                                    {juce::Point{-1, 0}, side, 2},
                                                    {juce::Point{1, 0}, side, 2}}) {
        const auto darker = std::min(edge.getPerceivedBrightness(), green.getPerceivedBrightness());
        const auto line = look::colour::page.getPerceivedBrightness();
        const auto limit = darker + (line - darker) * (scale < 1 ? 0.375f : 0.5f);
        const auto isDark = [limit](juce::Colour colour) { return colour.getPerceivedBrightness() < limit; };
        CAPTURE(scale);
        CAPTURE(position.track);
        CAPTURE(position.step);
        CAPTURE(direction.x);
        CAPTURE(direction.y);
        const auto colours = outwards(image, GridOnPage::slot(position), direction, scale);
        const auto borderAt = std::ranges::find_if(colours, isNear(edge, distance));
        const auto darkAt = std::find_if(borderAt, colours.end(), isDark);
        const auto greenAt = std::find_if(darkAt, colours.end(), isNear(green, 2));
        CHECK(greenAt != colours.end());
    }
}
} // namespace

TEST_CASE("a note is filled with the colour for its pitch and instrument, and its border has the instrument's")
{
    GridPicture picture{.pattern = {}, .cursor = {7, 0}, .selection = SlotRect::single({7, 0})};
    for (const auto number : {1, 12, 23, 34, 67, 99})
        for (const auto pitch : {Pitch::lowest, 77, 78, Pitch::highest})
            for (const auto track : {0, 5}) { // Any instrument can be on any track.
                picture.pattern.at({track, 10}) = Note{.pitch = Pitch{pitch}, .instrument = InstrumentNumber{number}};
                const auto image = test::drawGrid(picture);
                const auto slot = places.slot({track, 10});
                const auto at = [&](juce::Point<float> point) {
                    return image.getPixelAt(static_cast<int>(point.x), static_cast<int>(point.y));
                };
                const auto border = look::instrumentColour(number), fill = look::noteFill(Pitch{pitch}, border);
                CHECK(difference(at(slot.getTopLeft().translated(6.0f, 6.0f)), fill) <= 2); // Left of the name.
                CHECK(difference(at({slot.getCentreX(), slot.getBottom() - 7.0f}), border) <= 2); // The lip.
                CHECK(difference(at({slot.getX() + 2.0f, slot.getCentreY()}), border) <= 2);
                CHECK(difference(at({slot.getRight() - 3.0f, slot.getCentreY()}), border) <= 2);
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
        const auto fill = fillFor(pitch);
        CHECK(difference(all.colourAt(all.fullPartOfBar(pitch)), juce::Colours::white) <= 2);
        CHECK(difference(all.colourAt(places.slot(all.stopAt(pitch)).getCentre()), juce::Colours::white) <= 2);

        // Each system draws the edges of letters in its own way, so thin ones may not get quite as white.
        const auto halfwayToWhite = fill.interpolatedWith(juce::Colours::white, 0.5f);
        const auto inside = all.inside(pitch), details = inside.withTrimmedTop(11.5f).withTrimmedBottom(3.5f);
        const std::array parts{inside.withHeight(11.5f), details.withWidth(10.0f), details.withTrimmedLeft(14.0f),
                               insideFace(all.stopAt(pitch))};
        for (size_t part = 0; part < parts.size(); ++part) {
            CAPTURE(part); // The name, the number, the glide sign and the square of the stop.
            const auto pixels = (parts[part] * scale).toNearestInt();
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

TEST_CASE("the loudness bar shows where the loudness ends, and how far it could go")
{
    const EveryNoteWithItsStop all{2.0f};
    for (int pitch = Pitch::lowest; pitch <= Pitch::highest; ++pitch) {
        CAPTURE(pitch);
        const auto semitones = pitch - Pitch::lowest;
        const auto empty = all.colourAt(all.emptyPartOfBar(pitch));
        CHECK(test::contrast(all.colourAt(all.fullPartOfBar(pitch)), empty) >= (semitones <= 48 ? 2.7 : 1.33)); // C-4
        CHECK(test::contrast(empty, fillFor(pitch)) >= (semitones <= 60 ? 1.18 : 1.05));                        // C-5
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
    GridPicture picture{.pattern = {}, .cursor = {7, 0}, .selection = SlotRect::single({7, 0})};
    for (int pitch = Pitch::lowest; pitch <= Pitch::highest; ++pitch)
        picture.pattern.at(placeOf(pitch)) = Note{.pitch = Pitch{pitch}, .instrument = instrumentFor(pitch)};
    const auto played = test::drawGrid(picture, scale);
    picture.pattern.at({7, firstStep - 1}) = PatternBreak{};
    const auto neverPlayed = test::drawGrid(picture, scale);

    for (int pitch = Pitch::lowest; pitch <= Pitch::highest; ++pitch) {
        CAPTURE(pitch);
        // With the loudness bar, which has the colour of the name and is thick enough to show it on every system.
        const auto inside = (insideFace(placeOf(pitch)) * scale).toNearestInt();
        const auto text = shownInstead(look::colour::textOnNote, played, neverPlayed, inside);
        const auto fill = shownInstead(fillFor(pitch), played, neverPlayed, inside);
        const auto isEasyToSee = test::contrast(look::colour::textOnNote, fillFor(pitch)) >= 3.0; // Up to A-4.
        CHECK(test::contrast(text, fill) >= (isEasyToSee ? 1.9 : 1.25));
    }
}

TEST_CASE("the border touches the fill, without a dark line between them")
{
    const auto isBetween = [](int value, int fill, int border, int lightBorder) {
        return value >= std::min(fill, border) - 3 && value <= std::max(fill, lightBorder) + 3;
    };
    GridPicture picture{.pattern = test::fullPattern(), .cursor = {7, 0}, .selection = SlotRect::single({7, 0})};
    for (const auto scale : everyScale) {
        const auto image = test::drawGrid(picture, scale);
        for (int step = 0; step < stepCount; ++step) {
            CAPTURE(scale);
            CAPTURE(step);
            const auto& note = std::get<Note>(picture.pattern.at({5, step}));
            if (grid::noteName(note.pitch).containsChar('#'))
                continue; // The other names have a hyphen in the middle, and nothing above it.
            const auto border = look::instrumentColour(note.instrument.value());
            const auto light = border.interpolatedWith(juce::Colours::white, 0.22f); // At the very top.
            const auto fill = look::noteFill(note.pitch, border);
            const auto slot = places.slot({5, step});
            const auto x = static_cast<int>(slot.getCentreX() * scale);
            const auto lastY = static_cast<int>((slot.getY() + 8.0f) * scale);
            for (auto y = static_cast<int>((slot.getY() + 2.5f) * scale); y <= lastY; ++y) {
                const auto pixel = image.getPixelAt(x, y);
                CAPTURE(y);
                CHECK(isBetween(pixel.getRed(), fill.getRed(), border.getRed(), light.getRed()));
                CHECK(isBetween(pixel.getGreen(), fill.getGreen(), border.getGreen(), light.getGreen()));
                CHECK(isBetween(pixel.getBlue(), fill.getBlue(), border.getBlue(), light.getBlue()));
            }
        }
    }
}

TEST_CASE("a selected note keeps its border, with a dark line around it and a green frame outside the slot")
{
    GridOnPage t;
    // The line covers the dark part of the frame at the first step.
    t.context.toggles.setPlayheadStyle(PlayheadStyle::dash);
    const auto instrumentAt = [&](SlotPosition slot) { return std::get<Note>(t.pattern().at(slot)).instrument; };
    for (const auto scale : everyScale) {
        t.context.workspace.select(SlotRect::single(middle));
        checkFrame(t.draw(scale), middle, instrumentAt(middle), scale);
        for (const auto corner : corners) {
            t.context.workspace.select(SlotRect::single(corner));
            checkFrame(t.draw(scale), corner, instrumentAt(corner), scale);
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
    t.context.workspace.select(SlotRect::wholePattern());
    t.draw();
    t.context.workspace.select(SlotRect::single(middle));
    CHECK(largestDifference(before, t.draw()) <= 8); // Clipping can round a soft edge slightly differently.
}

TEST_CASE("on a silent track, only empty slots are hollow, so a stop looks as always in its whole slot")
{
    GridPicture picture{.pattern = {}, .cursor = {7, 0}, .selection = SlotRect::single({7, 0})};
    picture.pattern.at({2, 1}) = Stop{};
    picture.pattern.at({2, 5}) = Stop{};
    const auto plain = test::drawGrid(picture);
    picture.isSilent[2] = true;
    const auto silent = test::drawGrid(picture);
    const auto looksTheSame = [&](int step) {
        const auto slot = places.slot({2, step}).toNearestInt();
        return largestDifference(plain.getClippedImage(slot), silent.getClippedImage(slot)) == 0;
    };
    for (const auto step : {1, 5})
        CHECK(looksTheSame(step));
    for (const auto step : {0, 2, 4, 6})
        CHECK_FALSE(looksTheSame(step));
}

TEST_CASE("the sign of a silent track leaves room for the playhead on the first step")
{
    constexpr float reachOfTheLine = 2.0f;
    GridPicture picture{.pattern = {}, .cursor = {7, 9}, .selection = SlotRect::single({7, 9})};
    const auto plain = test::drawGrid(picture, 2.0f);
    picture.isSilent[2] = true;
    const auto silent = test::drawGrid(picture, 2.0f);
    const auto edge = places.trackLabel(2).removeFromRight(reachOfTheLine) * 2.0f;
    const auto area = edge.toNearestInt();
    CHECK(largestDifference(plain.getClippedImage(area), silent.getClippedImage(area)) == 0);
}

TEST_CASE("pictures of the note colours: a full pattern, a selected note close up, a drag and silent tracks")
{
    GridOnPage t;
    t.context.workspace.select(SlotRect::single({5, 18}));
    for (const auto& [scale, name] : {std::pair{0.6f, "notes-smallest"}, {1.0f, "notes-usual"}, {2.0f, "notes-sharp"}})
        test::keepToLookAt(t.draw(scale), name);

    std::vector<juce::Image> closeUps;
    for (const auto slot : {SlotPosition{5, 18}, SlotPosition{7, 31}, SlotPosition{0, 0}}) {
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

    REQUIRE(t.context.workspace.change(setMuted(2, true)));
    REQUIRE(t.context.workspace.change(setMuted(5, true)));
    t.settle();
    std::vector<juce::Image> silent;
    for (const auto scale : {1.0f, 0.6f})
        for (const auto cursor : {SlotPosition{2, 0}, SlotPosition{5, 3}}) {
            t.context.workspace.select(SlotRect::single(cursor));
            silent.push_back(t.draw(scale));
        }
    test::keepToLookAt(test::stacked({silent[0], silent[1]}), "notes-silent-usual");
    test::keepToLookAt(test::stacked({silent[2], silent[3]}), "notes-silent-smallest");
}

TEST_CASE("found out: the frame around the last slots in the smallest window")
{
    GridOnPage t;
    t.context.toggles.setPlayheadStyle(PlayheadStyle::dash);
    constexpr float scale = 0.6f;
    const auto green = look::colour::active, page = look::colour::page;
    const auto hex = [](juce::Colour colour) { return colour.toDisplayString(false).toStdString(); };
    for (const auto slot :
         {SlotPosition{7, 31}, SlotPosition{7, 0}, SlotPosition{7, 30}, SlotPosition{0, 31}, middle}) {
        t.context.workspace.select(SlotRect::single(slot));
        const auto image = t.draw(scale);
        const auto instrument = std::get<Note>(t.pattern().at(slot)).instrument.value();
        const auto edge = look::instrumentColour(instrument).interpolatedWith(juce::Colours::black, 0.47f);
        const auto darker = std::min(edge.getPerceivedBrightness(), green.getPerceivedBrightness());
        const auto limit = darker + (page.getPerceivedBrightness() - darker) * 0.375f;
        std::string line = "Found out: frame below track " + std::to_string(slot.track) + " step " +
                           std::to_string(slot.step) + ", instrument " + std::to_string(instrument) + ", edge " +
                           hex(edge) + ", dark below " + std::to_string(limit) + ":";
        for (const auto& colour : outwards(image, GridOnPage::slot(slot), {0, 1}, scale))
            line += " " + hex(colour) + "=" + std::to_string(colour.getPerceivedBrightness()).substr(0, 5) + "/" +
                    std::to_string(difference(colour, edge)) + "/" + std::to_string(difference(colour, green));
        MESSAGE(line);
        test::keepToLookAt(image, "trial-frame-" + juce::String{slot.track} + "-" + juce::String{slot.step});
    }
}
