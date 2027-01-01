#include "Drawing.h"
#include "ExamplePatterns.h"
#include "TestGrid.h"
#include "grid/Glass.h"
#include "grid/RaisedKey.h"
#include "grid/SlotMarks.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

using namespace iconsequence;
using grid::GridPicture;

namespace {
constexpr std::array everyScale{1.0f, 0.75f, 2.0f, 3.0f}; // 0.75 is the smallest window, 960 x 600, and 3 a 4K screen.
constexpr SlotPosition place{7, 9}; // Its lower edge is on a whole pixel at each of these.
const grid::GridLayout places{layout::areaBounds().grid.withZeroOrigin()};

// The sizes from the spec.
constexpr float width = 37.0f, height = 21.0f, sideBorder = 2.0f, topBorder = 1.5f, faceHeight = 13.25f;
constexpr float loudLip = 6.25f, softLip = 0.75f, stopLip = 2.675f;
constexpr int loud = 127, half = 64, soft = 1;

constexpr float lipOf(int velocity)
{
    return softLip + (loudLip - softLip) * static_cast<float>(velocity - soft) / static_cast<float>(loud - soft);
}

juce::Rectangle<float> tileAt(SlotPosition position)
{
    return places.slot(position).reduced(1.0f);
}

GridPicture pictureOf(SlotPosition position, const Slot& slot)
{
    GridPicture picture{.slots = {}, .cursor = {0, 0}, .selection = SlotRect::single({0, 0})};
    picture.slots.at(position) = slot;
    return picture;
}

Note noteOf(int instrument, int pitch = 60, int velocity = loud)
{
    return {.pitch = Pitch{pitch}, .instrument = InstrumentNumber{instrument}, .velocity = Velocity{velocity}};
}

int difference(juce::Colour a, juce::Colour b)
{
    return std::max({std::abs(a.getRed() - b.getRed()), std::abs(a.getGreen() - b.getGreen()),
                     std::abs(a.getBlue() - b.getBlue())});
}

juce::Colour mixed(juce::Colour colour, float other, float share)
{
    const auto part = [&](juce::uint8 value) {
        const auto own = static_cast<float>(value);
        return static_cast<juce::uint8>(juce::roundToInt(own + (other - own) * share));
    };
    return {part(colour.getRed()), part(colour.getGreen()), part(colour.getBlue())};
}

constexpr float white = 255.0f, black = 0.0f;

// One tile, close up. Points are from its lower left corner, in the units of the page, because a key stands there.
struct Tile {
    Tile(const GridPicture& picture, float drawnScale, SlotPosition position = place)
        : image{test::drawGrid(picture, drawnScale)}, bounds{tileAt(position)}, scale{drawnScale}
    {
    }

    juce::Colour at(float x, float up) const
    {
        const auto point = (bounds.getBottomLeft() + juce::Point{x, -up}) * scale;
        return image.getPixelAt(static_cast<int>(point.x), static_cast<int>(point.y));
    }

    // How high the middle of the pixel at this height is.
    float middleOfPixel(float up) const
    {
        return bounds.getBottom() - (std::floor((bounds.getBottom() - up) * scale) + 0.5f) / scale;
    }

    // How high the key in this tile stands. The next slot is empty and has the same colour behind it.
    float heightOfKey() const
    {
        const auto x = static_cast<int>((bounds.getX() + 5.0f) * scale), next = juce::roundToInt(39.0f * scale);
        const auto top = juce::roundToInt((bounds.getY() - 1.0f) * scale);
        const auto bottom = juce::roundToInt(bounds.getBottom() * scale);
        for (auto y = top; y < bottom; ++y)
            if (difference(image.getPixelAt(x, y), image.getPixelAt(x + next, y)) > 20)
                return bounds.getBottom() - static_cast<float>(y) / scale;
        return 0;
    }

    // The first and the last height in this part of the tile where something is nearly white.
    juce::Range<float> whiteRows(float left, float right, float lowest, float highest) const
    {
        const auto part = juce::Rectangle<float>::leftTopRightBottom(left, height - highest, right, height - lowest);
        const auto pixels = ((part + bounds.getPosition()) * scale).toNearestInt();
        std::vector<int> rows;
        for (int y = pixels.getY(); y < pixels.getBottom(); ++y)
            for (int x = pixels.getX(); x < pixels.getRight(); ++x)
                if (difference(image.getPixelAt(x, y), juce::Colours::white) < 60)
                    rows.push_back(y);
        REQUIRE_FALSE(rows.empty());
        const auto heightOf = [&](int row) { return bounds.getBottom() - static_cast<float>(row) / scale; };
        return {heightOf(rows.back() + 1), heightOf(rows.front())};
    }

    juce::Image image;
    juce::Rectangle<float> bounds;
    float scale;
};

// What the spec says about the body, at a height above the lower edge of the tile.
juce::Colour bodyColour(juce::Colour instrument, float up, float lip)
{
    const auto tall = lip + faceHeight + topBorder, fromTop = (tall - up) / tall;
    if (fromTop < 0.1f)
        return mixed(instrument, white, 0.25f * (0.1f - fromTop) / 0.1f);
    if (up > lip)
        return instrument;
    const auto below = (lip - up) / lip;
    if (below < 0.45f)
        return mixed(instrument, black, 0.12f * below / 0.45f);
    return mixed(instrument, black, 0.12f + 0.4f * (below - 0.45f) / 0.55f);
}

// The colour of a face with its glass top, at a place in the tile. GlassTest has the strengths of the glass.
juce::Colour faceColour(juce::Colour fill, float x, float up, float faceTop)
{
    return mixed(fill, white,
                 grid::glossAt({(x - sideBorder) / (width - 2 * sideBorder), (faceTop - up) / faceHeight}));
}

struct Key {
    Note note;
    juce::Colour body, face;
    float lip;
};

std::vector<Key> someKeys()
{
    std::vector<Key> keys;
    for (const auto number : {1, 12, 23, 58, 77, 99}) {
        const auto instrument = look::instrumentColour(number);
        for (const auto pitch : {Pitch::lowest, 77, Pitch::highest})
            for (const auto velocity : {loud, half, soft})
                keys.push_back({noteOf(number, pitch, velocity), instrument, look::noteFill(Pitch{pitch}),
                                lipOf(velocity)});
    }
    return keys;
}

GridPicture withStopsAndGlides()
{
    GridPicture picture{.slots = test::fullPattern(), .cursor = {3, 9}, .selection = SlotRect::single({3, 9})};
    for (int track = 0; track < trackCount; ++track)
        for (int step = 0; step < stepCount; ++step) {
            auto& slot = picture.slots.at({track, step});
            if ((track + step) % 5 == 3)
                slot = Stop{};
            else if ((track + step) % 5 == 0)
                std::get<Note>(slot).glide = true;
        }
    return picture;
}
} // namespace

TEST_CASE("the louder a note is, the higher it stands, up to its whole tile")
{
    for (const auto scale : everyScale) {
        CAPTURE(scale);
        const auto pixel = 1.0f / scale;
        auto last = 0.0f;
        std::vector<float> heights;
        for (int velocity = soft; velocity <= loud; ++velocity) {
            CAPTURE(velocity);
            const Tile tile{pictureOf(place, noteOf(1, 60, velocity)), scale};
            const auto stands = tile.heightOfKey();
            CHECK(std::abs(stands - (lipOf(velocity) + faceHeight + topBorder)) <= 0.51f * pixel);
            CHECK(stands >= last);
            if (stands > last)
                heights.push_back(stands);
            last = stands;
        }
        const auto steps = static_cast<int>(heights.size()) - 1;
        CHECK(std::abs(static_cast<float>(steps) - (loudLip - softLip) * scale) <= 1.0f); // One for each pixel.
        CHECK(std::abs(last - height) <= 0.51f * pixel);
    }
}

TEST_CASE("the body of a note is light at the top, plain at the sides and dark at the bottom")
{
    constexpr float scale = 4.0f;
    for (const auto& key : someKeys()) {
        CAPTURE(key.lip);
        const Tile tile{pictureOf(place, key.note), scale};
        const auto tall = tile.heightOfKey(), lip = tall - faceHeight - topBorder;
        const auto isBody = [&](float x, float up, int tolerance) {
            CAPTURE(up);
            CHECK(difference(tile.at(x, up), bodyColour(key.body, tile.middleOfPixel(up), lip)) <= tolerance);
        };
        for (const auto below : {0.1f, 0.6f, 1.1f}) // It is steep there.
            isBody(18.5f, tall - below, 6);
        for (const auto share : {0.1f, 0.3f, 0.5f, 0.7f, 0.9f})
            if (share * lip > 0.3f && (1 - share) * lip > 0.3f)
                isBody(18.5f, share * lip, lip < 1 ? 16 : 8); // In a flat lip, the shade changes within a pixel.
        for (const auto x : {0.7f, width - 0.7f})
            for (const auto up : {lip + 6.0f, lip + 9.0f, lip + 11.0f})
                isBody(x, up, 2);
    }
}

TEST_CASE("the face has the same size on every note and leaves an equal border at the left and the right")
{
    constexpr float scale = 4.0f;
    for (const auto& key : someKeys()) {
        CAPTURE(key.lip);
        const Tile tile{pictureOf(place, key.note), scale};
        const auto tall = tile.heightOfKey(), faceTop = tall - topBorder, faceBottom = faceTop - faceHeight;
        const auto middle = faceTop - 6.0f;
        const auto isFace = [&](float x, float up) {
            return difference(tile.at(x, up), faceColour(key.face, x, tile.middleOfPixel(up), faceTop)) <= 6;
        };
        // Half a pixel and more at each side of the edge.
        CHECK(isFace(6.0f, faceTop - 0.4f));
        CHECK(isFace(18.5f, faceBottom + 0.4f));
        CHECK(isFace(sideBorder + 0.4f, middle));
        CHECK(isFace(width - sideBorder - 0.4f, middle));
        CHECK(difference(tile.at(sideBorder - 0.4f, middle), key.body) <= 2);
        CHECK(difference(tile.at(width - sideBorder + 0.4f, middle), key.body) <= 2);
        CHECK(difference(tile.at(6.0f, faceTop + 0.4f), bodyColour(key.body, faceTop + 0.4f, faceBottom)) <= 10);
    }
}

TEST_CASE("the corners of the body and of the face are round")
{
    const auto body = look::instrumentColour(1), face = look::noteFill(Pitch{Pitch::lowest});
    for (const auto velocity : {loud, half, soft}) {
        CAPTURE(velocity);
        const Tile tile{pictureOf(place, noteOf(1, Pitch::lowest, velocity)), 4.0f};
        const auto tall = tile.heightOfKey(), lip = tall - faceHeight - topBorder;
        // On the diagonal, just outside each corner and just inside it. The edge is at 1.32, and at 0.95 on the face.
        constexpr float outsideBody = 1.0f, insideBody = 1.7f, outsideFace = 0.6f, insideFace = 1.3f;
        for (const auto isRight : {false, true}) {
            CAPTURE(isRight);
            const auto x = [&](float fromSide) { return isRight ? width - fromSide : fromSide; };
            for (const auto isLow : {false, true}) {
                CAPTURE(isLow);
                const auto up = [&](float inwards) { return isLow ? inwards : tall - inwards; };
                const auto isBody = [&](float inwards) {
                    const auto colour = bodyColour(body, tile.middleOfPixel(up(inwards)), lip);
                    return difference(tile.at(x(inwards), up(inwards)), colour) <= 12;
                };
                CHECK_FALSE(isBody(outsideBody));
                CHECK(((isLow && velocity != loud) || isBody(insideBody))); // A low note has its face there.
            }
            const auto faceTop = tall - topBorder;
            const auto fromFace = [&](float inwards) {
                const auto across = x(sideBorder + inwards), up = faceTop - inwards;
                return difference(tile.at(across, up), faceColour(face, across, tile.middleOfPixel(up), faceTop));
            };
            CHECK(fromFace(outsideFace) > 20);
            CHECK(fromFace(insideFace) <= 6);
        }
    }
}

TEST_CASE("a note shines at the two lower corners of its face, and nowhere else")
{
    constexpr float scale = 4.0f;
    for (const auto& key : someKeys()) {
        CAPTURE(key.lip);
        const Tile tile{pictureOf(place, key.note), scale};
        const auto lip = tile.heightOfKey() - faceHeight - topBorder;
        const auto strength = std::clamp((lip - 1.0f) / 3.0f, 0.0f, 1.0f);
        const auto nothing = lip < 1 ? 0.1f : 0.05f; // In a flat lip, the shade changes within a pixel.
        const auto whiteness = [&](float x, float up) { // How far from the colour of the body towards white.
            const auto plain = bodyColour(key.body, tile.middleOfPixel(up), lip), shown = tile.at(x, up);
            const auto way = 3 * 255 - plain.getRed() - plain.getGreen() - plain.getBlue();
            return static_cast<float>(shown.getRed() + shown.getGreen() + shown.getBlue() - plain.getRed() -
                                      plain.getGreen() - plain.getBlue()) /
                   static_cast<float>(way);
        };
        for (const auto isRight : {false, true}) {
            CAPTURE(isRight);
            const auto x = [&](float fromSide) { return isRight ? width - fromSide : fromSide; };
            // In the middle of the shine, on the diagonal.
            CHECK(whiteness(x(sideBorder + 0.53f), lip + 0.53f) == doctest::Approx(strength).epsilon(0.12));
            // Gone along both sides, so that no line runs under the face or up its sides.
            CHECK(std::abs(whiteness(x(sideBorder + 6.0f), lip - 0.4f)) <= nothing);
            CHECK(std::abs(whiteness(x(sideBorder - 0.6f), lip + 5.5f)) <= nothing);
            CHECK(whiteness(x(sideBorder + 3.0f), lip - 0.4f) < 0.7f * strength + nothing);
        }
        CHECK(std::abs(whiteness(width / 2, lip - 0.4f)) <= nothing);
    }
}

TEST_CASE("a shine touches the face at every size, with no line of the body between them")
{
    constexpr auto pitch = Pitch::lowest + 13; // Its fill has no red.
    const auto body = look::instrumentColour(1), face = look::noteFill(Pitch{pitch});
    for (const auto scale : {0.75f, 1.0f, 1.35f, 1.5f, 2.0f, 2.7f, 3.0f, 4.0f}) {
        CAPTURE(scale);
        const Tile tile{pictureOf(place, noteOf(1, pitch)), scale};
        const auto lip = tile.heightOfKey() - faceHeight - topBorder;
        for (const auto isRight : {false, true}) {
            CAPTURE(isRight);
            // From the face outwards, over the corner. Red is low in the face and in the body, and high in white.
            std::vector<int> reds;
            for (auto out = -3.0f; out < 0.4f; out += 0.25f / scale) {
                const auto x = sideBorder + 0.95f - out * 0.7f;
                reds.push_back(tile.at(isRight ? width - x : x, lip + 0.95f - out * 0.7f).getRed());
            }
            const auto brightest = std::ranges::max_element(reds);
            CHECK(*brightest > std::max(body.getRed(), face.getRed()) + 100);
            CHECK(std::ranges::is_sorted(reds.begin(), brightest)); // Brighter all the way, so there is no gap.
        }
    }
}

TEST_CASE("a stop is a low grey key, with a white square in the middle of the face, whatever note it ends")
{
    const juce::Colour fill{98, 106, 118}, border{162, 170, 182};
    for (const auto scale : everyScale) {
        CAPTURE(scale);
        auto picture = pictureOf(place, Stop{});
        const Tile alone{picture, scale};
        picture.slots.at({place.track, place.step - 3}) = noteOf(12);
        const Tile ofNote{picture, scale};
        for (const auto* tile : {&alone, &ofNote}) {
            const auto tall = tile->heightOfKey(), lip = tall - faceHeight - topBorder;
            CHECK(std::abs(lip - stopLip) <= 0.51f / scale);
            const auto middle = lip + faceHeight / 2;
            for (const auto x : {16.5f, 18.5f, 20.5f})
                for (const auto up : {middle - 2.0f, middle, middle + 2.0f})
                    CHECK(difference(tile->at(x, up), juce::Colours::white) <= 2);
            for (const auto& [x, up] :
                 {std::pair{18.5f, middle - 5.5f}, {18.5f, middle + 5.5f}, {12.5f, middle}, {24.5f, middle}})
                CHECK(difference(tile->at(x, up), juce::Colours::white) > 100);
            for (const auto up : {lip + 1.5f, 9.0f, lip + faceHeight - 1.5f}) // It has no glass top.
                CHECK(difference(tile->at(8.0f, up), fill) <= 2);
            CHECK(difference(tile->at(1.0f, 9.0f), border) <= (scale < 1 ? 60 : 2));
        }
    }
}

TEST_CASE("a note shows only its name, and beside it a curve when it glides, and both rise with the face")
{
    for (const auto velocity : {loud, half, soft}) {
        CAPTURE(velocity);
        auto note = noteOf(77, 60, velocity);
        const Tile plain{pictureOf(place, note), 4.0f};
        note.glide = true;
        const Tile gliding{pictureOf(place, note), 4.0f};
        const auto faceTop = plain.heightOfKey() - topBorder;
        // Round letters reach a little below the line they stand on.
        const auto name = plain.whiteRows(4.0f, 33.0f, faceTop - 11.4f, faceTop - 0.5f);
        CHECK(std::abs(name.getStart() - (faceTop - 10.7f)) <= 0.5f);
        CHECK(name.getLength() == doctest::Approx(8.3).epsilon(0.08));
        const auto curve = gliding.whiteRows(26.5f, 34.5f, faceTop - 11.4f, faceTop - 0.5f);
        CHECK(std::abs(curve.getStart() - (faceTop - 10.1f)) <= 0.5f);
        CHECK(std::abs(curve.getEnd() - (faceTop - 3.0f)) <= 0.5f);

        const auto face = look::noteFill(note.pitch);
        const auto up = faceTop - 11.5f;
        for (const auto* tile : {&plain, &gliding})
            for (auto x = 5.5f; x < width - 5.5f; x += 0.5f) // Under the name, where the loudness once was.
                CHECK(difference(tile->at(x, up), faceColour(face, x, tile->middleOfPixel(up), faceTop)) <= 2);
    }
}

TEST_CASE("the name does not touch the curve of a glide or the edge of the face")
{
    for (int pitch = Pitch::lowest; pitch <= Pitch::highest; ++pitch) {
        CAPTURE(pitch);
        auto note = noteOf(12, pitch);
        note.glide = true;
        const Tile tile{pictureOf(place, note), 4.0f};
        const auto face = look::noteFill(note.pitch);
        const auto isFree = [&](float x) {
            for (auto up = loudLip + 2.5f; up < loudLip + faceHeight - 2.5f; up += 0.25f) // Between the round corners.
                if (difference(tile.at(x, up), faceColour(face, x, up, loudLip + faceHeight)) > 24)
                    return false;
            return true;
        };
        CHECK(isFree(2.6f));
        CHECK(isFree(width - 2.3f));
        const auto between = {23.5f, 24.0f, 24.5f, 25.0f, 25.5f};
        CHECK(std::ranges::any_of(between, isFree));
    }
}

TEST_CASE("nothing of a note or a stop is drawn outside its slot")
{
    auto gliding = noteOf(1, Pitch::highest);
    gliding.glide = true;
    for (const auto scale : {1.0f, 0.75f, 2.0f, 3.0f, 1.35f, 1.7f, 2.7f})
        for (const auto position : {place, SlotPosition{2, 12}, SlotPosition{8, 31}, SlotPosition{15, 0}})
            for (const auto& slot : {Slot{gliding}, Slot{noteOf(23, 46, soft)}, Slot{Stop{}}}) {
                CAPTURE(scale);
                CAPTURE(position.track);
                const auto empty = test::drawGrid(pictureOf(position, Empty{}), scale);
                const auto drawn = test::drawGrid(pictureOf(position, slot), scale);
                const auto whole = (places.slot(position) * scale).getSmallestIntegerContainer();
                int changed = 0, changedOutside = 0;
                const auto around = whole.expanded(whole.getWidth()).getIntersection(drawn.getBounds());
                for (int y = around.getY(); y < around.getBottom(); ++y)
                    for (int x = around.getX(); x < around.getRight(); ++x)
                        if (drawn.getPixelAt(x, y) != empty.getPixelAt(x, y))
                            ++(whole.contains(x, y) ? changed : changedOutside);
                CHECK(changed > 0);
                CHECK(changedOutside == 0);
            }
}

TEST_CASE("the lip of a note, and the free part above a soft one, belong to it for clicks, drags and the wheel")
{
    constexpr SlotPosition target{5, 14};
    const auto lipOf = [](SlotPosition slot) {
        return juce::Point{tileAt(slot).getCentreX(), tileAt(slot).getBottom() - 1.0f};
    };
    const auto topOf = [](SlotPosition slot) {
        return juce::Point{tileAt(slot).getCentreX(), tileAt(slot).getY() + 1.0f};
    };
    const auto faceOf = [](SlotPosition slot) { return places.slot(slot).getCentre(); };
    const auto resultAt = [&](auto pointIn, auto act) {
        // On the heap, because a compiler can give each of the 13 grids that this makes a place of its own on the stack.
        const auto grid = std::make_unique<test::SevenInstrumentGrid>();
        auto& t = *grid;
        t.put(place, noteOf(4, 60, soft));
        t.tap({0, 0});
        act(t, pointIn);
        t.settle();
        return std::tuple{t.slots(), t.context.workspace.selection(), t.context.workspace.cursor()};
    };
    const auto unchanged = resultAt(faceOf, [](auto&, auto) {});
    const auto checkBoth = [&](auto act) {
        const auto onFace = resultAt(faceOf, act);
        CHECK(onFace != unchanged);
        CHECK(resultAt(lipOf, act) == onFace);
        CHECK(resultAt(topOf, act) == onFace);
    };

    checkBoth([](auto& t, auto pointIn) {
        t.finger.press(pointIn(place));
        t.finger.release();
    });
    checkBoth([&](auto& t, auto pointIn) {
        t.finger.press(pointIn(place));
        t.finger.dragTo(pointIn(target));
        t.finger.release();
    });
    checkBoth([](auto& t, auto pointIn) {
        t.finger.held = juce::ModifierKeys::rightButtonModifier;
        t.finger.press(pointIn(place));
        t.finger.release();
    });
    checkBoth([](auto& t, auto pointIn) {
        t.context.workspace.select(SlotRect::single(place));
        t.finger.moveWithNothingPressed(pointIn(place));
        t.finger.turnWheel(
            pointIn(place),
            {.deltaX = 0, .deltaY = 60.0f / 256.0f, .isReversed = false, .isSmooth = true, .isInertial = false});
    });
}

TEST_CASE("notes of one loudness have the same shape, wherever they lie between the pixels")
{
    const auto instrument = look::instrumentColour(5);
    const auto fill = look::noteFill(Pitch{60});
    for (const auto velocity : {loud, soft}) {
        CAPTURE(velocity);
        GridPicture picture{.slots = {}, .cursor = {7, 0}, .selection = SlotRect::single({7, 0})};
        for (auto& track : picture.slots.slots)
            track.fill(noteOf(5, 60, velocity));
        for (const auto scale : {0.75f, 1.35f, 1.7f, 2.7f, 4.6f}) {
            CAPTURE(scale);
            const auto image = test::drawGrid(picture, scale);
            const auto faceTop = lipOf(velocity) + faceHeight;
            const auto lip = std::round((faceTop + topBorder) * scale) / scale - faceHeight - topBorder;
            for (int track = 0; track < trackCount; ++track)
                for (int step = 0; step < stepCount; ++step) {
                    CAPTURE(track);
                    CAPTURE(step);
                    const auto tile = tileAt({track, step});
                    const auto at = [&](float x, float up) {
                        const auto point = (tile.getBottomLeft() + juce::Point{x, -up}) * scale;
                        return image.getPixelAt(static_cast<int>(point.x), static_cast<int>(point.y));
                    };
                    for (const auto below : {2.0f, 11.5f}) {
                        const auto row = std::floor((tile.getBottom() - faceTop + below) * scale) + 0.5f;
                        const auto wanted = faceColour(fill, 18.5f, tile.getBottom() - row / scale, lip + faceHeight);
                        CHECK(difference(at(18.5f, faceTop - below), wanted) <= 6);
                    }
                    if (velocity == loud) {
                        // Windows is up to 6 away from the spec in such a place, and a Mac, with coarser shading, 14.
                        const auto row = std::floor((tile.getBottom() - 4.5f) * scale) + 0.5f;
                        const auto wanted = bodyColour(instrument, tile.getBottom() - row / scale, lip);
                        CHECK(difference(at(18.5f, 4.5f), wanted) <= 16);
                        CHECK(at(18.5f, 1.0f).getBrightness() < instrument.getBrightness() * 0.85f);
                    } else {
                        CHECK(difference(at(18.5f, height - 1.5f), instrument) > 30); // The slot shows above it.
                    }
                    CHECK(difference(at(-1.0f, 9.0f), instrument) > 30);
                }
        }
    }
}

TEST_CASE("notes look the same whatever size was drawn before")
{
    const auto picture = withStopsAndGlides();
    const auto drawnAfter = [&](float before, float scale) {
        test::drawGrid(picture, before);
        return test::drawGrid(picture, scale);
    };
    for (const auto& [before, scale] : {std::pair{0.75f, 1.5f}, {1.5f, 0.75f}, {1.0f, 1.02f}, {2.0f, 1.98f}}) {
        CAPTURE(scale);
        CHECK(test::largestDifference(drawnAfter(before, scale), drawnAfter(3.7f, scale)) == 0);
    }
}

TEST_CASE("the notes know where the grid lies on the screen")
{
    struct Watched : juce::Component {
        void paint(juce::Graphics& g) override { seen = grid::Pixels::under(*this, g); }
        grid::Pixels seen;
    } watched;
    juce::Component window, page;
    window.setSize(1730, 1080);
    page.setSize(1280, 800);
    page.setTransform(juce::AffineTransform::scale(1.35f).translated(1.0f, 0.0f));
    window.addAndMakeVisible(page);
    watched.setBounds(9, 104, 1262, 328);
    page.addAndMakeVisible(watched);
    for (const auto sharpness : {1.0f, 2.0f}) {
        window.createComponentSnapshot(window.getLocalBounds(), true, sharpness);
        CHECK(watched.seen.perUnit == doctest::Approx(1.35f * sharpness).epsilon(0.0001));
        CHECK(watched.seen.origin.x == doctest::Approx((9 * 1.35f + 1.0f) * sharpness).epsilon(0.0001));
        CHECK(watched.seen.origin.y == doctest::Approx(104 * 1.35f * sharpness).epsilon(0.0001));
    }
}

TEST_CASE("in a window of any size, drawing a part of the grid again changes nothing")
{
    struct Window : juce::Component {
        void paint(juce::Graphics& g) override { g.fillAll(look::colour::page); }
    } window;
    test::TestGrid t;
    t.openPattern(test::fullPattern());
    juce::Component page;
    window.setSize(1728, 1080);
    page.setSize(1280, 800);
    t.grid.setTopLeftPosition(layout::areaBounds().grid.getPosition());
    page.addAndMakeVisible(t.grid);
    window.addAndMakeVisible(page);
    for (const auto size : {1.35f, 0.83f})
        for (const auto sharpness : {1.0f, 2.0f}) {
            CAPTURE(size);
            CAPTURE(sharpness);
            page.setTransform(juce::AffineTransform::scale(size).translated(0.5f, 0.0f));
            const auto area = window.getLocalArea(&page, t.grid.getBounds());
            const auto whole = window.createComponentSnapshot(window.getLocalBounds(), true, sharpness);
            auto image = whole.createCopy();
            for (auto x = area.getX(); x < area.getRight(); x += 7) { // As the line does while the song plays.
                juce::Graphics g{image};
                g.addTransform(juce::AffineTransform::scale(sharpness));
                g.reduceClipRegion(area.withX(x).withWidth(7));
                window.paintEntireComponent(g, true);
            }
            CHECK(test::largestDifference(whole, image) <= 8); // Clipping can round a soft edge slightly differently.
        }
}

TEST_CASE("a key can have a tile of any size, with borders as thick as always")
{
    const auto body = juce::Colours::orange, face = juce::Colours::darkblue, behind = juce::Colours::lightgrey;
    const auto draw = [&](juce::Rectangle<float> tile, float lip) {
        juce::Image image{juce::Image::RGB, 240, 240, true};
        juce::Graphics g{image};
        g.fillAll(behind);
        g.addTransform(juce::AffineTransform::scale(4.0f));
        const grid::Pixels pixels{.perUnit = 4.0f, .origin = {}};
        grid::drawRaisedKey(g, {tile, lip, pixels}, body, face, pixels);
        return image;
    };
    // Each differs from the one before it only in one direction.
    for (const auto& tile : {juce::Rectangle{5.0f, 5.0f, 50.0f, 28.0f}, juce::Rectangle{5.0f, 5.0f, 50.0f, 20.0f},
                             juce::Rectangle{5.0f, 5.0f, 24.0f, 20.0f}, juce::Rectangle{5.0f, 5.0f, 24.0f, 44.0f}})
        for (const auto lip : {6.25f, 3.0f}) {
            CAPTURE(tile.getHeight());
            CAPTURE(lip);
            const auto image = draw(tile, lip);
            const auto at = [&](juce::Point<float> point) {
                return image.getPixelAt(static_cast<int>(point.x * 4.0f), static_cast<int>(point.y * 4.0f));
            };
            const auto top = tile.getY() + 6.25f - lip, faceBottom = tile.getBottom() - lip, x = tile.getCentreX();
            const auto middle = (top + faceBottom) / 2;
            CHECK(difference(at({tile.getX() + 1.7f, middle}), body) <= 2);
            CHECK(difference(at({tile.getX() + 2.3f, middle}), face) <= 2);
            CHECK(difference(at({tile.getRight() - 1.7f, middle}), body) <= 2);
            CHECK(difference(at({tile.getRight() - 2.3f, middle}), face) <= 2);
            CHECK(at({x, top - 0.3f}) == behind);
            CHECK(difference(at({x, top + 1.8f}), face) <= 2);
            CHECK(difference(at({x, faceBottom - 0.3f}), face) <= 2);
            CHECK(difference(at({x, faceBottom + 0.3f}), body) <= 12);
            CHECK(difference(at({x, tile.getBottom() - 0.2f}), mixed(body, black, 0.5f)) <= 12);
            for (const auto& outside : {juce::Point{tile.getX(), top}, tile.getBottomRight().translated(-0.2f, -0.2f),
                                        tile.getBottomRight().translated(0.4f, -5.0f)})
                CHECK(at(outside) == behind);
        }
}

TEST_CASE("the shading lies exactly on its key, wherever the key lies inside a pixel")
{
    const auto body = juce::Colours::orange, behind = juce::Colours::white;
    constexpr float lip = 14.0f; // Higher than any in the grid, so that the sides are dark above the round corners.
    const juce::Rectangle tile{10.0f, 19.75f, 37.0f, 22.25f}; // The key is 30 high then, and ends at 42.

    // A key lies at the nearest quarter of a pixel, or at the nearest half when a unit has 2 pixels.
    struct Place {
        float perUnit, asked, drawn;
    };
    for (const auto& [perUnit, asked, drawn] :
         {Place{1, 0, 0}, {1, 0.12f, 0}, {1, 0.13f, 0.25f}, {1, 0.4f, 0.5f}, {1, 0.75f, 0.75f}, {1, 0.9f, 1},
          Place{2, 0, 0}, {2, 0.2f, 0}, {2, 0.3f, 0.5f}, {2, 0.8f, 1}}) {
        CAPTURE(perUnit);
        CAPTURE(asked);
        juce::Image image{juce::Image::RGB, 120, 120, true};
        {
            juce::Graphics g{image};
            g.fillAll(behind);
            g.addTransform(juce::AffineTransform::scale(perUnit));
            const grid::Pixels pixels{.perUnit = perUnit, .origin = {}};
            grid::drawRaisedKey(g, {tile + juce::Point{asked, asked} / perUnit, lip, pixels}, body, body, pixels);
        }
        const auto left = tile.getX() * perUnit + drawn, right = tile.getRight() * perUnit + drawn;
        const auto bottom = tile.getBottom() * perUnit + drawn, middle = (left + right) / 2;
        // The body and its shading cover the same part of each pixel.
        const auto check = [&](float x, float y, float covered) {
            CAPTURE(x);
            CAPTURE(y);
            const auto below = std::min(1.0f, (lip - (bottom - y) / perUnit) / lip);
            const auto dark = 0.12f + 0.4f * (below - 0.45f) / 0.55f;
            const auto wanted = behind.interpolatedWith(body, covered);
            const auto shown = image.getPixelAt(static_cast<int>(x), static_cast<int>(y));
            CHECK(difference(shown, mixed(wanted, black, dark * covered)) <= 6);
        };
        const auto firstColumn = std::floor(left) + 0.5f, lastColumn = std::ceil(right) - 0.5f;
        const auto lastRow = std::ceil(bottom) - 0.5f;
        // The last row that lies wholly above the round corners. In one that they begin in, a side is no longer full.
        const auto aboveCorners = std::floor(bottom - grid::keyCorner * perUnit) - 0.5f;
        check(firstColumn, aboveCorners, firstColumn + 0.5f - left);
        check(lastColumn, aboveCorners, right - lastColumn + 0.5f);
        check(middle, lastRow, bottom - lastRow + 0.5f);
        check(middle, aboveCorners, 1);
    }
}

TEST_CASE("pictures of raised notes, close up")
{
    GridPicture picture{.slots = {}, .cursor = {15, 0}, .selection = SlotRect::single({15, 0})};
    const std::array velocities{127, 110, 90, 70, 64, 50, 30, 15, 1};
    const std::array keys{std::pair{7, 88}, std::pair{1, 36}, std::pair{6, 69}, std::pair{3, 78}};
    for (int track = 0; track < 4; ++track)
        for (int step = 0; step < static_cast<int>(velocities.size()); ++step) {
            const auto [instrument, pitch] = keys[static_cast<size_t>(track)];
            auto note = noteOf(instrument, pitch, velocities[static_cast<size_t>(step)]);
            note.glide = track == 3;
            picture.slots.at({track, step}) = note;
        }
    // A stop right beside its note, one further away, and one that ends no note.
    picture.slots.at({4, 0}) = noteOf(4, 45);
    picture.slots.at({4, 2}) = Stop{};
    picture.slots.at({4, 3}) = Stop{};
    for (const auto& [step, velocity] : {std::pair{4, loud}, {6, half}, {8, soft}}) {
        picture.slots.at({4, step}) = noteOf(4, 57, velocity);
        picture.slots.at({4, step + 1}) = Stop{};
    }
    const auto part = places.slots(SlotRect::spanning({0, 0}, {4, 9})).expanded(5.0f);
    for (const auto& [scale, name] : {std::pair{0.75f, "raised-smallest"},
                                      {1.0f, "raised-usual"},
                                      {1.5f, "raised-smallest-sharp"},
                                      {2.0f, "raised-sharp"},
                                      {4.0f, "raised-close-up"}}) {
        const auto image = test::drawGrid(picture, scale);
        test::keepToLookAt(image.getClippedImage((part * scale).getSmallestIntegerContainer()), name);
    }
}
