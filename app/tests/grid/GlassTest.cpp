#include "Drawing.h"
#include "TestGrid.h"
#include "grid/Glass.h"
#include "grid/SlotMarks.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>

using namespace iconsequence;
using grid::GridPicture;

namespace {
const grid::GridLayout places{layout::areaBounds().grid.withZeroOrigin()};

// How far a colour is from the fill towards white, taken from the channel that has the most room for it.
float lightOver(juce::Colour fill, juce::Colour shown)
{
    const auto darkest = std::min({fill.getRed(), fill.getGreen(), fill.getBlue()});
    const auto shownThere = darkest == fill.getRed()     ? shown.getRed()
                            : darkest == fill.getGreen() ? shown.getGreen()
                                                         : shown.getBlue();
    return static_cast<float>(shownThere - darkest) / static_cast<float>(255 - darkest);
}

// Every pitch once, with many instruments and every loudness.
Note noteFor(int pitch)
{
    return {.pitch = Pitch{pitch},
            .instrument = InstrumentNumber{1 + pitch * 7 % InstrumentNumber::highest},
            .velocity = Velocity{1 + pitch * 31 % Velocity::highest},
            .glide = pitch % 3 == 0};
}

SlotPosition placeFor(int pitch)
{
    const auto index = pitch - Pitch::lowest;
    return {.track = index / 16, .step = 2 * (index % 16)};
}
} // namespace

TEST_CASE("the light on a glass top is strong at its upper edge, ends in a curve, and is soft at its lower edge")
{
    const auto at = [](float x, float y) { return grid::glossAt({x, y}); };
    CHECK(at(0.5f, 0) == doctest::Approx(0.46));
    CHECK(at(0.5f, 0.06f) == doctest::Approx(0.34));
    CHECK(at(0.5f, 0.47f) == doctest::Approx(0.15).epsilon(0.1));
    CHECK(at(0.5f, 0.6f) == 0);
    CHECK(at(0.5f, 1) == doctest::Approx(0.16));

    const auto endOfUpperLight = [&](float x) {
        auto y = 0.0f;
        for (; at(x, y) > 0; y += 0.005f)
            CHECK(at(x, y + 0.005f) <= at(x, y));
        return y;
    };
    CHECK(endOfUpperLight(0.5f) == doctest::Approx(0.5).epsilon(0.06));
    for (const auto x : {0.0f, 1.0f}) // A little higher at the sides.
        CHECK(endOfUpperLight(x) == doctest::Approx(endOfUpperLight(0.5f) - 0.1f).epsilon(0.02));
}

TEST_CASE("every note has the same glass top, whatever its pitch, its instrument and its loudness")
{
    constexpr float scale = 4.0f;
    GridPicture picture{.slots = {}, .cursor = {7, 31}, .selection = SlotRect::single({7, 31})};
    for (int pitch = Pitch::lowest; pitch <= Pitch::highest; ++pitch)
        picture.slots.at(placeFor(pitch)) = noteFor(pitch);
    const auto image = test::drawGrid(picture, scale);

    for (int pitch = Pitch::lowest; pitch <= Pitch::highest; ++pitch) {
        CAPTURE(pitch);
        const auto lip = 0.75f + 5.5f * static_cast<float>(noteFor(pitch).velocity.value() - 1) / 126.0f;
        const auto tile = places.slot(placeFor(pitch)).reduced(grid::noteMargin);
        const auto face = grid::RaisedKey{tile, lip, {.perUnit = scale, .origin = {}}}.face * scale;
        const auto left = juce::roundToInt(face.getX() + 1.0f * scale); // Beside the name and between the corners.
        for (int row = juce::roundToInt(1.25f * scale); row < juce::roundToInt(12.0f * scale); ++row) {
            CAPTURE(row);
            const auto shown = image.getPixelAt(left, juce::roundToInt(face.getY()) + row);
            const juce::Point middle{static_cast<float>(left) + 0.5f - face.getX(), static_cast<float>(row) + 0.5f};
            const auto wanted = grid::glossAt(middle / juce::Point{face.getWidth(), face.getHeight()});
            CHECK(std::abs(lightOver(look::noteFill(Pitch{pitch}), shown) - wanted) <= 0.03f);
        }
    }
}

TEST_CASE("pictures of glass tops")
{
    GridPicture picture{.slots = {}, .cursor = {4, 12}, .selection = SlotRect::spanning({0, 12}, {4, 14})};
    for (int track = 0; track < 5; ++track)
        for (int step = 0; step < 16; ++step)
            picture.slots.at({track, step}) = Note{.pitch = Pitch{37 + 5 * step + track},
                                                   .instrument = InstrumentNumber{1 + track * 2},
                                                   .velocity = Velocity{std::max(1, 127 - 30 * track)},
                                                   .glide = step % 5 == 4};
    picture.slots.at({2, 3}) = Stop{};
    for (const auto scale : {0.75f, 1.0f, 1.5f, 2.0f, 4.0f}) {
        const auto image = test::drawGrid(picture, scale);
        const auto part = (places.slot({0, 0}).getUnion(places.slot({4, 15})) * scale).toNearestInt();
        test::keepToLookAt(image.getClippedImage(part), "glass-tops-" + juce::String{scale});
    }
}
