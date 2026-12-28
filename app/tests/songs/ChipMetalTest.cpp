#include "SongRig.h"
#include "songs/Chip.h"
#include "songs/ColumnBox.h"
#include "songs/SongPicture.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <vector>

using namespace iconsequence;
using patterns::PatternMetal;

namespace {
const juce::Colour grey{0xff808080};

float lightAt(const juce::Image& image, juce::Point<int> place)
{
    return image.getPixelAt(place.x, place.y).getPerceivedBrightness();
}

float differenceAt(const juce::Image& one, const juce::Image& other, juce::Point<int> place)
{
    return std::abs(lightAt(one, place) - lightAt(other, place));
}

// The chip alone, without a number, as on a sharp screen.
juce::Image chipWith(PatternMetal metal, juce::Colour fill = grey)
{
    constexpr int width = 74, height = 42;
    juce::Image image{juce::Image::ARGB, width, height, true, juce::SoftwareImageType{}};
    juce::Graphics g{image};
    songs::ChipMetals metals{std::make_unique<juce::SoftwareImageType>()};
    songs::paintChip(g, image.getBounds().toFloat(), {fill, metal}, metals);
    return image;
}

// A slot of the Pattern Grid, twice as large as on the page.
juce::Image slotWith(songs::SlotFace face)
{
    songs::SlotBox box;
    box.show(face);
    return box.createComponentSnapshot(box.getLocalBounds(), true, 2.0f);
}

int brightStripes(const juce::Image& chip)
{
    const auto lineAt = [&](int x) { return lightAt(chip, {x, chip.getHeight() * 3 / 5}); };
    int stripes = 0;
    for (int x = 7; x < chip.getWidth() - 7; ++x)
        stripes += lineAt(x) > lineAt(x - 1) && lineAt(x) >= lineAt(x + 1) && lineAt(x) > lineAt(x - 4) + 0.02f &&
                   lineAt(x) > lineAt(x + 4) + 0.02f;
    return stripes;
}
} // namespace

TEST_CASE("the metal of a chip covers its edge evenly on all sides, and all of it grows with the amount")
{
    // How much of the colours below still shows there.
    const auto shown = [](float strength, juce::Point<int> place) {
        const auto redAt = [&](juce::Colour fill) {
            return chipWith({strength, 4}, fill).getPixelAt(place.x, place.y).getFloatRed();
        };
        return redAt(juce::Colours::white) - redAt(juce::Colours::black);
    };
    for (const auto place :
         {juce::Point{20, 1}, {37, 1}, {54, 1}, {20, 40}, {37, 40}, {54, 40}, {1, 14}, {1, 28}, {72, 14}, {72, 28}}) {
        CAPTURE(place.x);
        CAPTURE(place.y);
        const auto plain = shown(0, place);
        CHECK(plain > 0.4f);
        CHECK(shown(1, place) < 0.05f);
        CHECK(shown(0.5f, place) / plain > 0.45f);
        CHECK(shown(0.5f, place) / plain < 0.7f);
    }
    CHECK(shown(1, {37, 24}) > 0.2f); // Inside the border

    const auto plain = chipWith({});
    const auto change = [&](float strength) {
        const auto chip = chipWith({strength, 4});
        float sum = 0;
        for (int y = 0; y < chip.getHeight(); ++y)
            for (int x = 0; x < chip.getWidth(); ++x)
                sum += differenceAt(chip, plain, {x, y});
        return sum;
    };
    CHECK(change(0.25f) > 0.15f * change(1));
    CHECK(change(0.44f) > 1.2f * change(0.25f));
    CHECK(change(0.66f) > 1.2f * change(0.44f));
    CHECK(change(1) > 1.2f * change(0.66f));
}

TEST_CASE("the metal of a chip stays inside its round corners")
{
    const auto plain = chipWith({}), metal = chipWith({1, 4});
    for (const auto corner : {juce::Point{0, 0}, {73, 0}, {0, 41}, {73, 41}}) {
        CHECK(plain.getPixelAt(corner.x, corner.y).getAlpha() < 60);
        CHECK(metal.getPixelAt(corner.x, corner.y).getAlpha() < 60);
    }
}

TEST_CASE("the higher the chords of a pattern, the closer together are the lights on its chip")
{
    const auto low = brightStripes(chipWith({1, 0})), middle = brightStripes(chipWith({1, 6})),
               high = brightStripes(chipWith({1, 12}));
    CHECK(low > 0);
    CHECK(middle > low);
    CHECK(high > middle);
}

TEST_CASE("the number and the frame of a selected chip look the same with metal as without")
{
    for (const auto fill : {juce::Colour{0xffffd060}, juce::Colour{0xff104030}}) {
        songs::SlotFace face{.slot = {0, 0}, .number = 88, .fill = fill, .isSelected = true};
        const auto plain = slotWith(face);
        face.metal = {1, 4};
        const auto metal = slotWith(face);
        REQUIRE(plain.getWidth() == 2 * songs::SlotBox::width);
        int whiteInPlain = 0, whiteInBoth = 0;
        for (int y = 8; y < 34; ++y)
            for (int x = 20; x < 58; ++x)
                if (plain.getPixelAt(x, y) == juce::Colours::white) {
                    ++whiteInPlain;
                    whiteInBoth += metal.getPixelAt(x, y) == juce::Colours::white;
                }
        CHECK(whiteInPlain > 50);
        CHECK(whiteInBoth == whiteInPlain);
        for (const auto place : {juce::Point{4, 22}, {73, 22}, {38, 4}, {38, 41}}) {
            CHECK(plain.getPixelAt(place.x, place.y) == look::colour::active);
            CHECK(metal.getPixelAt(place.x, place.y) == look::colour::active);
        }
    }
}

TEST_CASE("the picture of a song shows the metal of its patterns, also on small chips")
{
    std::vector<test::ColumnNumbers> columns;
    for (int place = 0; place < 60; ++place)
        columns.push_back({place, 100 + place, 200 + place, 300 + place});
    auto song = test::songWithColumns(columns);
    auto withArps = song;
    for (auto& pattern : withArps.patterns)
        if (shownNumber(pattern.id) < 100) // The upper row
            std::get<Note>(pattern.at({0, 0})).arp.emplace().set(0, 4);
    for (const int side : {936, 156}) {
        CAPTURE(side);
        const auto layout = songs::songPictureLayout(60, side, side > 500 ? 2.0f : 1.0f);
        const auto digits = songs::digitShapes();
        const auto plain = songs::songPicture(song, layout, digits, *look::palette()),
                   metal = songs::songPicture(withArps, layout, digits, *look::palette());
        const auto mostIn = [&](int row) {
            const auto top = juce::roundToInt(layout.top + static_cast<float>(row) * layout.slotHeight);
            float most = 0;
            for (int y = top + 1; y < top + juce::roundToInt(layout.slotHeight) - 1; ++y)
                for (int x = 0; x < side; ++x)
                    most = std::max(most, differenceAt(plain, metal, {x, y}));
            return most;
        };
        CHECK(mostIn(0) > 0.15f);
        CHECK(mostIn(1) == 0);
    }
}
