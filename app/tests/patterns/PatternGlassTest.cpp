#include "app.h"
#include "patterns/PatternGlass.h"
#include "patterns/GlassChip.h"
#include "patterns/GlassPicture.h"

#include <doctest/doctest.h>

using namespace iconsequence;
using patterns::glassWith;

namespace {
juce::Image filledWith(juce::Colour colour, int width, int height)
{
    juce::Image image{juce::Image::ARGB, width, height, false, juce::SoftwareImageType{}};
    image.clear(image.getBounds(), colour);
    return image;
}
} // namespace

TEST_CASE("the chip of a pattern without automation notes has no glass")
{
    CHECK(glassWith(0, false) == patterns::PatternGlass{});
    CHECK(glassWith(0, true) == patterns::PatternGlass{});
    CHECK(glassWith(0, true).share() == 0);
}

TEST_CASE("the first automation notes count more than the later ones, and from 16 on none counts")
{
    for (const bool hasNotes : {false, true}) {
        CAPTURE(hasNotes);
        CHECK(glassWith(1, hasNotes).isThere());
        CHECK(glassWith(1, hasNotes).amount() == 0);
        CHECK(glassWith(2, hasNotes).amount() == doctest::Approx(0.197).epsilon(0.01));
        CHECK(glassWith(4, hasNotes).amount() == doctest::Approx(0.381).epsilon(0.01));
        CHECK(glassWith(8, hasNotes).amount() == doctest::Approx(0.633).epsilon(0.01));
        CHECK(glassWith(16, hasNotes).amount() == 1);
        CHECK(glassWith(100, hasNotes).amount() == 1);
    }
}

TEST_CASE("a chip is all of glass with automation alone, and beside notes the more, the more automation there is")
{
    for (const int automation : {1, 4, 16})
        CHECK(glassWith(automation, false).share() == 1);
    CHECK(glassWith(1, true).share() == doctest::Approx(0.16));
    CHECK(glassWith(2, true).share() == doctest::Approx(0.325).epsilon(0.01));
    CHECK(glassWith(4, true).share() == doctest::Approx(0.48).epsilon(0.01));
    CHECK(glassWith(8, true).share() == doctest::Approx(0.692).epsilon(0.01));
    CHECK(glassWith(16, true).share() == doctest::Approx(1));
}

TEST_CASE("every automation note counts the same, whatever it changes")
{
    Pattern pattern;
    pattern.at({0, 0}) = Note{.pitch = Pitch{60}};
    pattern.at({0, 3}) = Stop{};
    pattern.automation[{0, 0}] = {.changes = {{"track.1.volume", 90.0}, {"master.volume", 50.0}}};
    pattern.automation[{1, 0}] = {.changes = {{"track.1.volume", 90.0}}, .glide = true};
    pattern.automation[{3, 31}] = {};
    const auto colours = patterns::colouredPattern(pattern, patterns::SongSounds{makeNewSong()}, *look::palette());
    REQUIRE(patterns::filledSlots(colours) > 0);
    CHECK(patterns::glassOf(pattern, colours) == glassWith(3, true));
    CHECK(patterns::glassOf(pattern, {}) == glassWith(3, false));
}

TEST_CASE("a finished chip has as much of the plain chip as its share leaves, in every place")
{
    constexpr int width = 74, height = 42;
    for (const int automation : {1, 4, 8, 16}) {
        CAPTURE(automation);
        const auto withPlain = [&](juce::Colour plain) {
            patterns::GlassChip chip{.glass = glassWith(automation, true),
                                     .size = {width, height},
                                     .plain = filledWith(plain, width, height),
                                     .below = filledWith(juce::Colours::orange, width, height),
                                     .behind = {},
                                     .number = {}};
            return patterns::pictureOf(chip, juce::SoftwareImageType{});
        };
        const auto black = withPlain(juce::Colours::black), white = withPlain(juce::Colours::white);
        const auto left = 1 - glassWith(automation, true).share();
        for (const auto place : {juce::Point{37, 21}, {12, 30}, {37, 2}, {60, 39}, {2, 20}}) {
            CAPTURE(place.x);
            CAPTURE(place.y);
            const auto shown = [&](const juce::Image& chip) { return chip.getPixelAt(place.x, place.y).getFloatRed(); };
            CHECK(shown(white) - shown(black) == doctest::Approx(left).epsilon(0.03));
        }
    }
}

TEST_CASE("the glass bends the light, so near its edge one sees colours from farther inside")
{
    constexpr int width = 74, height = 42;
    auto band = filledWith(juce::Colours::black, width, height);
    band.clear({8, 0, 8, height}, juce::Colours::white);
    const auto seenWith = [&](const juce::Image& below) {
        const patterns::GlassChip chip{.glass = glassWith(16, true),
                                       .size = {width, height},
                                       .plain = filledWith(juce::Colours::black, width, height),
                                       .below = below,
                                       .behind = {},
                                       .number = {}};
        return patterns::pictureOf(chip, juce::SoftwareImageType{});
    };
    const auto with = seenWith(band), without = seenWith(filledWith(juce::Colours::black, width, height));
    const auto whiteAt = [&](int x) {
        return with.getPixelAt(x, 21).getFloatRed() - without.getPixelAt(x, 21).getFloatRed();
    };
    for (const int x : {1, 4, 10, 14}) // The band alone would begin at 8.
        CHECK(whiteAt(x) > 0.4f);
    for (const int x : {18, 37, 60})
        CHECK(std::abs(whiteAt(x)) < 0.02f);
}

TEST_CASE("the pictures of the glass are read exactly")
{
    using patterns::GlassPicture;
    constexpr int width = GlassPicture::width, height = GlassPicture::height;
    juce::Image image{juce::Image::RGB, width, height, false, juce::SoftwareImageType{}};
    const auto colourAt = [](int x,
                             int y) { // Smooth on the left and rough on the right, so lines are packed differently.
        const auto rough = x > width / 2 ? x * 71 + y * 193 + x * y * 7 : 0;
        const auto channel = [](int number) { return static_cast<juce::uint8>(number % 256); };
        return juce::Colour{channel(x / 2 + rough), channel(y + rough * 3), channel(x + y + rough * 5)};
    };
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
            image.setPixelAt(x, y, colourAt(x, y));
    juce::MemoryOutputStream png;
    REQUIRE(juce::PNGImageFormat{}.writeImageToStream(image, png));

    const auto read = GlassPicture::read(static_cast<const char*>(png.getData()), static_cast<int>(png.getDataSize()));
    REQUIRE(read.red.size() == GlassPicture::points);
    int wrong = 0;
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            const auto at = static_cast<size_t>(y) * GlassPicture::width + static_cast<size_t>(x);
            const auto byteOf = [at](const GlassPicture::Field& field) { return juce::roundToInt(field[at] * 255); };
            const auto colour = colourAt(x, y);
            wrong += byteOf(read.red) != colour.getRed() || byteOf(read.green) != colour.getGreen() ||
                     byteOf(read.blue) != colour.getBlue();
        }
    CHECK(wrong == 0);
}
