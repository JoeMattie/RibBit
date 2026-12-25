#include "Drawing.h"
#include "ExamplePatterns.h"
#include "TestGrid.h"
#include "grid/RaisedKey.h"
#include "grid/SlotMarks.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

using namespace iconsequence;
using grid::GridPicture;

namespace {
constexpr std::array everyScale{1.0f, 0.6f, 2.0f, 3.0f}; // 0.6 is the smallest window, and 3 a 4K screen.
constexpr SlotPosition place{3, 9};
const grid::GridLayout places{layout::areaBounds().grid.withZeroOrigin()};

juce::Rectangle<float> tileAt(SlotPosition position)
{
    return places.slot(position).reduced(1.0f);
}

GridPicture pictureOf(SlotPosition position, const Slot& slot)
{
    GridPicture picture{.pattern = {}, .cursor = {7, 0}, .selection = SlotRect::single({7, 0})};
    picture.pattern.at(position) = slot;
    return picture;
}

Note noteOf(int instrument, int pitch = 60)
{
    return {.pitch = Pitch{pitch}, .instrument = InstrumentNumber{instrument}};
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

// What the spec says about the body, at a share of its height from the top.
juce::Colour bodyColour(juce::Colour instrument, float height)
{
    if (height < 0.12f)
        return mixed(instrument, white, 0.22f * (0.12f - height) / 0.12f);
    if (height < 0.86f)
        return instrument;
    if (height < 0.93f)
        return mixed(instrument, black, 0.28f * (height - 0.86f) / 0.07f);
    return mixed(instrument, black, 0.28f + 0.22f * (height - 0.93f) / 0.07f);
}

// One tile, close up. Points are from its top left corner, in the units of the page.
struct Tile {
    Tile(const GridPicture& picture, float drawnScale, SlotPosition position = place)
        : image{test::drawGrid(picture, drawnScale)}, bounds{tileAt(position)}, scale{drawnScale}
    {
    }

    juce::Colour at(float x, float y) const
    {
        const auto point = (bounds.getPosition() + juce::Point{x, y}) * scale;
        return image.getPixelAt(static_cast<int>(point.x), static_cast<int>(point.y));
    }

    // The middle of the pixel that holds this height, as a share of the height of the tile.
    float shareOf(float y) const
    {
        const auto row = std::floor((bounds.getY() + y) * scale) + 0.5f;
        return (row / scale - bounds.getY()) / bounds.getHeight();
    }

    // The first and the last height in this part of the tile where something is nearly white.
    juce::Range<float> whiteRows(juce::Rectangle<float> part) const
    {
        const auto pixels = ((part + bounds.getPosition()) * scale).toNearestInt();
        std::vector<int> rows;
        for (int y = pixels.getY(); y < pixels.getBottom(); ++y)
            for (int x = pixels.getX(); x < pixels.getRight(); ++x)
                if (difference(image.getPixelAt(x, y), juce::Colours::white) < 60)
                    rows.push_back(y);
        REQUIRE_FALSE(rows.empty());
        const auto heightOf = [&](int row) { return static_cast<float>(row) / scale - bounds.getY(); };
        return {heightOf(rows.front()), heightOf(rows.back() + 1)};
    }

    juce::Image image;
    juce::Rectangle<float> bounds;
    float scale;
};

struct Key {
    Note note;
    juce::Colour body, face;
};

std::vector<Key> someKeys()
{
    std::vector<Key> keys;
    for (const auto number : {1, 12, 23, 58, 77, 99}) {
        const auto instrument = look::instrumentColour(number);
        for (const auto pitch : {Pitch::lowest, 77, Pitch::highest})
            keys.push_back({noteOf(number, pitch), instrument, look::noteFill(Pitch{pitch}, instrument)});
    }
    return keys;
}
} // namespace

TEST_CASE("the body of a note is light at the top, plain at the sides and dark at the bottom")
{
    for (const auto scale : {2.0f, 3.0f, 4.0f})
        for (const auto& key : someKeys()) {
            CAPTURE(scale);
            const Tile tile{pictureOf(place, key.note), scale};
            for (const auto y : {0.6f, 1.2f, 1.9f, 32.0f, 33.0f, 34.0f, 35.0f, 36.0f, 36.6f}) {
                CAPTURE(y);
                CHECK(difference(tile.at(18.5f, y), bodyColour(key.body, tile.shareOf(y))) <= 6); // It is steep there.
            }
            for (const auto y : {8.0f, 15.0f, 22.0f, 26.0f})
                for (const auto x : {1.2f, 35.8f}) {
                    CAPTURE(y);
                    CHECK(difference(tile.at(x, y), bodyColour(key.body, tile.shareOf(y))) <= 2);
                }
        }
}

TEST_CASE("the face leaves an equal border at three sides, and a lip three times as thick with a light line below it")
{
    constexpr float scale = 4.0f, width = 37.0f, border = 2.5f, lip = 7.5f, faceBottom = width - lip;
    for (const auto& key : someKeys()) {
        const Tile tile{pictureOf(place, key.note), scale};
        const auto lightLine = mixed(key.body, white, 0.5f);
        const auto isFace = [&](float x, float y) { return difference(tile.at(x, y), key.face) <= 2; };
        // The middle of the pixel at each side of the edge.
        CHECK(isFace(18.5f, border + 0.4f));
        CHECK(difference(tile.at(18.5f, border - 0.4f), bodyColour(key.body, tile.shareOf(border - 0.4f))) <= 3);
        CHECK(isFace(border + 0.4f, 15.0f));
        CHECK(difference(tile.at(border - 0.4f, 15.0f), key.body) <= 2);
        CHECK(isFace(width - border - 0.4f, 15.0f));
        CHECK(difference(tile.at(width - border + 0.4f, 15.0f), key.body) <= 2);
        CHECK(isFace(18.5f, faceBottom - 0.4f));
        CHECK(difference(tile.at(18.5f, faceBottom + 0.5f), lightLine) <= 2);
        const auto below = faceBottom + 1.4f;
        CHECK(difference(tile.at(18.5f, below), bodyColour(key.body, tile.shareOf(below))) <= 3);
        // The light line also goes up around the lower corners of the face, but not around the upper ones.
        for (const auto x : {border + 0.7f, width - border - 0.7f}) {
            CHECK(difference(tile.at(x, faceBottom - 0.9f), lightLine) <= 2);
            CHECK(difference(tile.at(x, border + 0.6f), lightLine) > 2);
        }
    }
}

TEST_CASE("the corners of the body and of the face are round")
{
    const auto note = noteOf(1, Pitch::lowest);
    const auto body = look::instrumentColour(1), face = look::noteFill(note.pitch, body);
    const Tile tile{pictureOf(place, note), 4.0f};
    // On the diagonal, just outside each corner and just inside it.
    constexpr float outsideBody = 1.4f, insideBody = 1.9f, outsideFace = 3.4f, insideFace = 3.9f, width = 37.0f;
    for (const auto isRight : {false, true}) {
        const auto x = [&](float fromSide) { return isRight ? width - fromSide : fromSide; };
        for (const auto isLow : {false, true}) {
            const auto y = [&](float fromEdge) { return isLow ? width - fromEdge : fromEdge; };
            const auto isBody = [&](float inwards) {
                const auto colour = bodyColour(body, tile.shareOf(y(inwards)));
                return difference(tile.at(x(inwards), y(inwards)), colour) <= 8;
            };
            CHECK_FALSE(isBody(outsideBody));
            CHECK(isBody(insideBody));
        }
        CHECK(difference(tile.at(x(outsideFace), outsideFace), body) <= 40);
        CHECK(difference(tile.at(x(insideFace), insideFace), face) <= 2);
    }
}

TEST_CASE("a stop is a raised key too, with its square in the middle of the face")
{
    for (const auto scale : everyScale) {
        CAPTURE(scale);
        auto picture = pictureOf(place, Stop{});
        const Tile alone{picture, scale};
        const auto note = noteOf(12);
        picture.pattern.at({place.track, place.step - 3}) = note;
        const Tile ofNote{picture, scale};
        const auto instrument = look::instrumentColour(12);
        CHECK(difference(ofNote.at(18.5f, 6.0f), look::noteFill(note.pitch, instrument)) <= 2);
        CHECK(difference(ofNote.at(18.5f, 34.0f), bodyColour(instrument, ofNote.shareOf(34.0f))) <= 10);
        CHECK(difference(alone.at(18.5f, 34.0f), bodyColour(look::colour::outline, alone.shareOf(34.0f))) <= 10);
        for (const auto* tile : {&alone, &ofNote}) {
            const auto sign = tile == &alone ? look::colour::textQuiet : juce::Colours::white;
            for (const auto x : {15.0f, 18.5f, 22.0f})
                for (const auto y : {12.6f, 16.0f, 19.4f})
                    CHECK(difference(tile->at(x, y), sign) <= 2);
            for (const auto& [x, y] : {std::pair{18.5f, 8.7f}, {18.5f, 23.3f}, {11.0f, 16.0f}, {26.0f, 16.0f}})
                CHECK(difference(tile->at(x, y), sign) > 20);
        }
    }
}

TEST_CASE("the name, the number, the glide line and the loudness bar have their places on the face")
{
    auto note = noteOf(77, 60);
    note.glide = true;
    note.velocity = Velocity{Velocity::highest};
    const Tile tile{pictureOf(place, note), 4.0f};
    // Round letters reach a little below the line they stand on.
    CHECK(tile.whiteRows({4.0f, 3.0f, 29.0f, 13.0f}).getEnd() == doctest::Approx(14.75).epsilon(0.03));
    CHECK(tile.whiteRows({4.0f, 16.0f, 12.0f, 9.2f}).getEnd() == doctest::Approx(24.5).epsilon(0.02));
    const auto glide = tile.whiteRows({19.0f, 15.5f, 14.0f, 9.5f});
    CHECK(glide.getStart() == doctest::Approx(16.25).epsilon(0.03));
    CHECK(glide.getEnd() == doctest::Approx(23.75).epsilon(0.03));
    const auto bar = tile.whiteRows({5.0f, 25.0f, 27.0f, 4.0f});
    CHECK(bar.getStart() == doctest::Approx(25.25).epsilon(0.01));
    CHECK(bar.getEnd() == doctest::Approx(28.0).epsilon(0.01));
    CHECK(difference(tile.at(4.2f, 26.6f), juce::Colours::white) <= 2);
    CHECK(difference(tile.at(32.8f, 26.6f), juce::Colours::white) <= 2);
    CHECK(difference(tile.at(3.8f, 26.6f), juce::Colours::white) > 20);
    CHECK(difference(tile.at(33.2f, 26.6f), juce::Colours::white) > 20);
}

TEST_CASE("nothing of a note or a stop is drawn outside its tile")
{
    auto loud = noteOf(1, Pitch::highest);
    loud.glide = true;
    // At sizes in between, a body can lie up to a quarter of a pixel beside its place.
    for (const auto& [scale, allowed] :
         {std::pair{1.0f, 0}, {0.6f, 0}, {2.0f, 0}, {3.0f, 0}, {1.35f, 32}, {1.7f, 32}, {2.7f, 64}})
        for (const auto& slot : {Slot{loud}, Slot{noteOf(23, 46)}, Slot{Stop{}}}) {
            CAPTURE(scale);
            const auto empty = test::drawGrid(pictureOf(place, Empty{}), scale);
            const auto drawn = test::drawGrid(pictureOf(place, slot), scale);
            const auto tile = (tileAt(place) * scale).getSmallestIntegerContainer();
            int changed = 0, changedOutside = 0;
            const auto around = tile.expanded(tile.getWidth());
            for (int y = around.getY(); y < around.getBottom(); ++y)
                for (int x = around.getX(); x < around.getRight(); ++x)
                    if (const auto change = difference(drawn.getPixelAt(x, y), empty.getPixelAt(x, y)); change > 0)
                        ++(tile.contains(x, y) || change <= allowed ? changed : changedOutside);
            CHECK(changed > 0);
            CHECK(changedOutside == 0);
        }
}

TEST_CASE("the lip of a note belongs to it for a click, a drag, the right button and the wheel")
{
    constexpr SlotPosition target{5, 14};
    const auto lipOf = [](SlotPosition slot) {
        return juce::Point{tileAt(slot).getCentreX(), tileAt(slot).getBottom() - 1.0f};
    };
    const auto faceOf = [](SlotPosition slot) { return places.slot(slot).getCentre().translated(0, -6.0f); };
    const auto resultAt = [&](auto pointIn, auto act) {
        test::SevenInstrumentGrid t;
        t.put(place, noteOf(4));
        t.tap({0, 0});
        act(t, pointIn);
        t.settle();
        return std::tuple{t.pattern(), t.context.workspace.selection(), t.context.workspace.cursor()};
    };
    const auto unchanged = resultAt(faceOf, [](auto&, auto) {});
    const auto checkBoth = [&](auto act) {
        const auto onFace = resultAt(faceOf, act);
        CHECK(onFace != unchanged);
        CHECK(resultAt(lipOf, act) == onFace);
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
        t.finger.moveWithNothingPressed(pointIn(place));
        t.finger.turnWheel(pointIn(place), {.deltaX = 0, .deltaY = 60.0f / 256.0f, .isReversed = false,
                                            .isSmooth = true, .isInertial = false});
    });
}

TEST_CASE("every note of a pattern has the same shape, wherever it lies between the pixels")
{
    const auto instrument = look::instrumentColour(5);
    const auto fill = look::noteFill(Pitch{60}, instrument);
    GridPicture picture{.pattern = {}, .cursor = {7, 0}, .selection = SlotRect::single({7, 0})};
    for (auto& track : picture.pattern.slots)
        track.fill(Note{.pitch = Pitch{60}, .instrument = InstrumentNumber{5}});
    for (const auto scale : {0.6f, 1.35f, 1.7f, 2.7f, 4.6f}) {
        CAPTURE(scale);
        const auto image = test::drawGrid(picture, scale);
        for (int track = 0; track < trackCount; ++track)
            for (int step = 0; step < stepCount; ++step) {
                CAPTURE(track);
                CAPTURE(step);
                const auto tile = tileAt({track, step});
                const auto at = [&](float x, float y) {
                    const auto point = (tile.getPosition() + juce::Point{x, y}) * scale;
                    return image.getPixelAt(static_cast<int>(point.x), static_cast<int>(point.y));
                };
                CHECK(difference(at(18.5f, 4.4f), fill) <= 2);
                CHECK(difference(at(18.5f, 32.0f), instrument) <= 30); // The lip, near the light line.
                CHECK(at(18.5f, 35.0f).getBrightness() < instrument.getBrightness() * 0.85f);
                CHECK(at(-1.0f, 18.5f) != instrument);
            }
    }
}

TEST_CASE("a grid looks as before after it was on a screen with another sharpness")
{
    const GridPicture picture{.pattern = test::fullPattern(), .cursor = {3, 9}, .selection = SlotRect::single({3, 9})};
    for (const auto scale : {0.6f, 1.35f, 2.0f}) {
        CAPTURE(scale);
        const auto before = test::drawGrid(picture, scale), sharper = test::drawGrid(picture, 2.0f * scale);
        const auto after = test::drawGrid(picture, scale);
        int changed = 0;
        for (int y = 0; y < before.getHeight(); ++y)
            for (int x = 0; x < before.getWidth(); ++x)
                changed += before.getPixelAt(x, y) != after.getPixelAt(x, y) ? 1 : 0;
        CHECK(changed == 0);
        CHECK(sharper.getWidth() >= 2 * before.getWidth() - 1);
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
            int largest = 0;
            for (int y = 0; y < whole.getHeight(); ++y)
                for (int x = 0; x < whole.getWidth(); ++x)
                    largest = std::max(largest, difference(whole.getPixelAt(x, y), image.getPixelAt(x, y)));
            CHECK(largest <= 8); // Clipping can round a soft edge slightly differently.
        }
}

TEST_CASE("a key can have any width and height, with borders as thick as always")
{
    const auto body = juce::Colours::orange, face = juce::Colours::darkblue, behind = juce::Colours::black;
    const auto draw = [&](juce::Rectangle<float> bounds) {
        juce::Image image{juce::Image::RGB, 240, 240, true};
        juce::Graphics g{image};
        g.fillAll(behind);
        g.addTransform(juce::AffineTransform::scale(4.0f));
        grid::drawRaisedKey(g, bounds, body, face, {.perUnit = 4.0f, .origin = {}});
        return image;
    };
    for (const auto& bounds : {juce::Rectangle{5.0f, 5.0f, 50.0f, 28.0f}, juce::Rectangle{5.0f, 5.0f, 24.0f, 44.0f}}) {
        const auto image = draw(bounds);
        const auto at = [&](juce::Point<float> point) {
            return image.getPixelAt(static_cast<int>(point.x * 4.0f), static_cast<int>(point.y * 4.0f));
        };
        const auto middle = bounds.getCentre();
        CHECK(difference(at({bounds.getX() + 2.2f, middle.y}), body) <= 2);
        CHECK(difference(at({bounds.getX() + 2.8f, middle.y}), face) <= 2);
        CHECK(difference(at({bounds.getRight() - 2.2f, middle.y}), body) <= 2);
        CHECK(difference(at({bounds.getRight() - 2.8f, middle.y}), face) <= 2);
        CHECK(difference(at({middle.x, bounds.getY() + 2.8f}), face) <= 2);
        CHECK(difference(at({middle.x, bounds.getBottom() - 7.8f}), face) <= 2);
        CHECK(difference(at({middle.x, bounds.getBottom() - 7.0f}), mixed(body, white, 0.5f)) <= 2);
        CHECK(difference(at({middle.x, bounds.getBottom() - 0.2f}), mixed(body, black, 0.5f)) <= 8);
        for (const auto& outside : {bounds.getTopLeft(), bounds.getBottomRight().translated(-0.2f, -0.2f)})
            CHECK(at(outside) == behind);
    }
}

TEST_CASE("pictures of raised notes, close up")
{
    GridPicture picture{.pattern = test::fullPattern(), .cursor = {1, 6}, .selection = SlotRect::single({1, 6})};
    for (const auto step : {3, 8, 11}) {
        picture.pattern.at({1, step}) = Stop{};
        picture.pattern.at({1, step - 1}) = Empty{};
    }
    picture.pattern.at({0, 4}) = Stop{};
    picture.pattern.at({0, 5}) = Stop{};
    const auto part = places.slots(SlotRect::spanning({0, 0}, {2, 12})).expanded(5.0f);
    for (const auto& [scale, name] : {std::pair{0.6f, "raised-smallest"},
                                      {1.0f, "raised-usual"},
                                      {2.0f, "raised-sharp"},
                                      {4.0f, "raised-close-up"}}) {
        const auto image = test::drawGrid(picture, scale);
        test::keepToLookAt(image.getClippedImage((part * scale).getSmallestIntegerContainer()), name);
    }
}

TEST_CASE("found out: the lip of every track in the smallest window")
{
    constexpr float scale = 0.6f;
    const auto instrument = look::instrumentColour(5);
    GridPicture picture{.pattern = {}, .cursor = {7, 0}, .selection = SlotRect::single({7, 0})};
    for (auto& track : picture.pattern.slots)
        track.fill(Note{.pitch = Pitch{60}, .instrument = InstrumentNumber{5}});
    const auto image = test::drawGrid(picture, scale);
    for (int track = 0; track < trackCount; ++track) {
        const auto tile = tileAt({track, 9});
        const auto x = static_cast<int>((tile.getX() + 18.5f) * scale);
        const auto lip = static_cast<int>((tile.getY() + 32.0f) * scale);
        std::string line = "Found out: lip on track " + std::to_string(track) + ", tile from " +
                           std::to_string(tile.getY() * scale) + ", instrument " +
                           instrument.toDisplayString(false).toStdString() + ", looked at row " + std::to_string(lip) +
                           ":";
        for (int y = lip - 3; y <= lip + 5; ++y)
            line += " " + std::to_string(y) + "=" + image.getPixelAt(x, y).toDisplayString(false).toStdString() + "/" +
                    std::to_string(difference(image.getPixelAt(x, y), instrument));
        MESSAGE(line);
    }
    test::keepToLookAt(image, "trial-lip");
}
