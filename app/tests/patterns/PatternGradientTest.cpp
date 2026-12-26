#include "app.h"
#include "look/Oklab.h"
#include "patterns/PatternGradient.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>

using namespace iconsequence;
using patterns::ColouredPattern;

namespace {
int largestDifference(juce::Colour one, juce::Colour other)
{
    return std::max({std::abs(one.getRed() - other.getRed()), std::abs(one.getGreen() - other.getGreen()),
                     std::abs(one.getBlue() - other.getBlue())});
}

std::optional<juce::Colour>& at(ColouredPattern& pattern, int track, int step)
{
    return pattern.at(static_cast<size_t>(track)).at(static_cast<size_t>(step));
}

// The gradient on a chip of 132 x 66, twice as large as the one in the arranger on a sharp screen, or on a smaller one.
juce::Image drawnOnChip(const ColouredPattern& pattern, juce::Point<int> size = {132, 66})
{
    juce::Image chip{juce::Image::RGB, size.x, size.y, true};
    juce::Graphics g{chip};
    g.setFillType(patterns::fillWith(patterns::gradientOf(pattern), chip.getBounds().toFloat()));
    g.fillRect(chip.getBounds());
    return chip;
}

// Which slots of a track have colour, from the first step on, such as "##..".
std::string colouredSlots(const Pattern& pattern, int track)
{
    const auto coloured = patterns::colouredPattern(pattern);
    std::string slots;
    for (const auto& note : coloured.at(static_cast<size_t>(track)))
        slots += note ? '#' : '.';
    return slots;
}

std::string withDots(std::string slots)
{
    slots.resize(stepCount, '.');
    return slots;
}

// Every slot has a note, and no two neighbours are alike.
Pattern fullPattern()
{
    Pattern pattern;
    for (int track = 0; track < tracksInPattern; ++track)
        for (int step = 0; step < stepCount; ++step)
            pattern.at({track, step}) =
                Note{.pitch = Pitch{Pitch::lowest + (step * 7 + track * 19) % (Pitch::highest - Pitch::lowest)},
                     .instrument = InstrumentNumber{1 + (step * 5 + track * 23) % InstrumentNumber::highest}};
    return pattern;
}

// Single and held notes on every track, up to all edges.
ColouredPattern someNotes()
{
    struct Held {
        int track, first, last;
        juce::uint32 fill;
    };
    const std::vector<Held> notes{
        {0, 0, 0, 0xff006b4f},   {0, 8, 8, 0xff006b4f},   {0, 16, 19, 0xffc04be0}, {1, 4, 4, 0xffff8f5a},
        {1, 28, 31, 0xff3d55e8}, {2, 12, 12, 0xfff2d23a}, {3, 31, 31, 0xffff4d9a},
    };
    ColouredPattern pattern;
    for (const auto& note : notes)
        for (int step = note.first; step <= note.last; ++step)
            at(pattern, note.track, step) = juce::Colour{note.fill};
    return pattern;
}
} // namespace

TEST_CASE("a gradient has the colours that the calculation gives")
{
    // Worked out by another program, with the rule that is in PatternGradient.cpp.
    constexpr std::array columns{0, 1, 9, 17, 26, 32, 38, 49, 57, 64, 65};
    constexpr std::array lines{0, 1, 4, 12, 20, 28, 32, 33};
    constexpr std::array<std::array<juce::uint32, columns.size()>, lines.size()> expected{{
        {0xff036c4f, 0xff036c4f, 0xff26784b, 0xff006d50, 0xffa651cc, 0xffbf4bdf, 0xffc04be0, 0xffa74de8, 0xff5754ed,
         0xff4855ea, 0xff4855ea},
        {0xff026c4f, 0xff016c4f, 0xff2c7949, 0xff006c50, 0xffa651cc, 0xffc04be0, 0xffc04be0, 0xffa64de8, 0xff5254ec,
         0xff4655ea, 0xff4655ea},
        {0xff006b4f, 0xff006b4f, 0xff5d7f31, 0xff006b4f, 0xffa751cc, 0xffc04be0, 0xffc04be0, 0xff9d4deb, 0xff4655ea,
         0xff4155e9, 0xff4155e9},
        {0xff647f2d, 0xff827f17, 0xffff8f5a, 0xffb08000, 0xfff17484, 0xffc854de, 0xffc04de0, 0xff6653ef, 0xff3d55e8,
         0xff3d55e8, 0xff3d55e8},
        {0xffd47f31, 0xffdb8138, 0xfff78c50, 0xffefb221, 0xfff2d23a, 0xfff4c208, 0xffde64d8, 0xff6855ef, 0xff5355ec,
         0xff6854ee, 0xff6c53ee},
        {0xffd97f2c, 0xffdc802f, 0xffeb8f2e, 0xffedb817, 0xfff1cb2d, 0xfff2bc00, 0xffee7ba2, 0xffab51e4, 0xfff349a6,
         0xffff4d9a, 0xffff4d9a},
        {0xffdc7e28, 0xffdd8029, 0xffea8f1f, 0xffedaf00, 0xffefbe04, 0xfff7aa00, 0xffea75ae, 0xffc54ed4, 0xfff74aa2,
         0xfffe4d9b, 0xfffe4d9b},
        {0xffdc7e28, 0xffde7f28, 0xffe98f1d, 0xffedac00, 0xfff0b900, 0xfff9a400, 0xffe972b2, 0xffc84ed1, 0xfff64aa3,
         0xfffe4d9b, 0xfffe4c9b},
    }};
    const auto gradient = patterns::gradientOf(someNotes());
    REQUIRE(gradient.getBounds() == juce::Rectangle{66, 34});
    for (size_t line = 0; line < lines.size(); ++line)
        for (size_t column = 0; column < columns.size(); ++column) {
            CAPTURE(columns[column]);
            CAPTURE(lines[line]);
            const juce::Colour colour{expected[line][column]};
            CHECK(largestDifference(gradient.getPixelAt(columns[column], lines[line]), colour) <= 1);
        }
}

TEST_CASE("the gradient fills a chip from edge to edge")
{
    struct Pixel {
        int x, y;
        juce::uint32 colour;
    };
    // From the same calculation, for a chip of this size. Only where the colours change slowly, because each system
    // enlarges an image in its own way.
    const std::vector<Pixel> expected{
        {0, 0, 0xff026c4f}, {66, 0, 0xffc04be0}, {131, 0, 0xff4755ea}, {2, 8, 0xff006b4f},
        {35, 8, 0xff006b4f}, {66, 8, 0xffc04be0}, {118, 8, 0xff4355e9}, {131, 24, 0xff3d55e8},
        {52, 41, 0xfff2d23a}, {131, 58, 0xffff4d9a}, {0, 65, 0xffdd7f29}, {131, 65, 0xfffe4d9b},
    };
    const auto chip = drawnOnChip(someNotes());
    for (const auto& pixel : expected) {
        CAPTURE(pixel.x);
        CAPTURE(pixel.y);
        CHECK(largestDifference(chip.getPixelAt(pixel.x, pixel.y), juce::Colour{pixel.colour}) <= 5);
    }
}

TEST_CASE("an edge of a chip has no colour of the opposite edge, however small the chip is")
{
    const juce::Colour dark{0xff101010}, light{0xfff0f0f0};
    ColouredPattern lighterToTheRight, lighterDownwards;
    for (int track = 0; track < tracksInPattern; ++track) {
        at(lighterToTheRight, track, 0) = dark;
        at(lighterToTheRight, track, stepCount - 1) = light;
    }
    for (int step = 0; step < stepCount; ++step) {
        at(lighterDownwards, 0, step) = dark;
        at(lighterDownwards, tracksInPattern - 1, step) = light;
    }

    // The last three are as on a sharp screen, on a page of 1280 x 800, and in the smallest window.
    for (const juce::Point size :
         {juce::Point{132, 66}, juce::Point{66, 33}, juce::Point{33, 16}, juce::Point{24, 12}}) {
        CAPTURE(size.x);
        const auto toTheRight = drawnOnChip(lighterToTheRight, size), downwards = drawnOnChip(lighterDownwards, size);
        const auto lightAcross = [&](int x) { return toTheRight.getPixelAt(x, size.y / 2).getRed(); };
        const auto lightDown = [&](int y) { return downwards.getPixelAt(size.x / 2, y).getRed(); };
        for (int x = 1; x < size.x; ++x) {
            CAPTURE(x);
            CHECK(lightAcross(x) + 1 >= lightAcross(x - 1));
        }
        for (int y = 1; y < size.y; ++y) {
            CAPTURE(y);
            CHECK(lightDown(y) + 1 >= lightDown(y - 1));
        }
    }
}

TEST_CASE("one note gives the whole chip its fill")
{
    ColouredPattern pattern;
    const juce::Colour fill{0xff0085a1};
    at(pattern, 2, 20) = fill;
    const auto chip = drawnOnChip(pattern);
    for (const juce::Point pixel : {juce::Point{0, 0}, juce::Point{131, 0}, juce::Point{84, 41}, juce::Point{131, 65}})
        CHECK(largestDifference(chip.getPixelAt(pixel.x, pixel.y), fill) <= 1);
}

TEST_CASE("between two notes of opposite hues, the chip is as colourful as they are")
{
    const auto chromaOf = [](juce::Colour colour) {
        const auto [lightness, a, b] = look::oklabOf(colour);
        return std::hypot(a, b);
    };
    // C-1 and C-2, F-3 and F-4, A#5 and A-6.
    for (const auto& [left, right] : {std::pair{0xff4a8900, 0xffa252e4}, {0xff00b4c4, 0xffff7982},
                                      {0xffc4ccff, 0xffffc56f}}) {
        CAPTURE(left);
        ColouredPattern pattern;
        for (int track = 0; track < tracksInPattern; ++track) {
            at(pattern, track, 12) = juce::Colour{left};
            at(pattern, track, 19) = juce::Colour{right};
        }
        const auto least = std::min(chromaOf(juce::Colour{left}), chromaOf(juce::Colour{right}));
        const auto gradient = patterns::gradientOf(pattern);
        int greyer = 0;
        for (int x = 0; x < gradient.getWidth(); ++x)
            greyer += chromaOf(gradient.getPixelAt(x, gradient.getHeight() / 2)) < 0.9 * least ? 1 : 0;
        CHECK(greyer <= 1); // Exactly between them no hue is left to bring back.
    }
}

TEST_CASE("a note has colour in its own slot, and one that a stop ends in every slot up to the stop")
{
    Pattern pattern;
    pattern.at({0, 0}) = Note{};
    pattern.at({0, 3}) = Note{};
    pattern.at({0, 6}) = Stop{};
    CHECK(colouredSlots(pattern, 0) == withDots("#..####"));
    CHECK(colouredSlots(pattern, 1) == withDots(""));

    SUBCASE("a stop that ends no note has none")
    {
        pattern.at({0, 9}) = Stop{};
        pattern.at({1, 2}) = Stop{};
        CHECK(colouredSlots(pattern, 0) == withDots("#..####"));
        CHECK(colouredSlots(pattern, 1) == withDots(""));
    }
    SUBCASE("a note that rings on past the end of the pattern has only its own slot, as in the grid")
    {
        pattern.at({3, 5}) = PatternBreak{};
        CHECK(colouredSlots(pattern, 0) == withDots("#..#"));
        CHECK(colouredSlots(pattern, 3) == withDots(""));
    }
}

TEST_CASE("the colours are the fills in the grid, and only a pitch changes them")
{
    const Note low{.pitch = Pitch{40}, .instrument = InstrumentNumber{3}};
    const Note high{.pitch = Pitch{90}, .instrument = InstrumentNumber{17}};
    Pattern pattern;
    pattern.at({1, 4}) = low;
    pattern.at({3, 31}) = high;
    const auto coloured = patterns::colouredPattern(pattern);
    CHECK(coloured[1][4] == look::noteFill(low.pitch));
    CHECK(coloured[3][31] == look::noteFill(high.pitch));

    const auto with = [&](const Note& note) {
        auto changed = pattern;
        changed.at({1, 4}) = note;
        return patterns::colouredPattern(changed);
    };
    CHECK(with({.pitch = low.pitch, .instrument = low.instrument, .velocity = Velocity{1}, .glide = true}) == coloured);
    CHECK(with({.pitch = low.pitch, .instrument = InstrumentNumber{4}}) == coloured);
    CHECK(with({.pitch = Pitch{41}, .instrument = low.instrument}) != coloured);
}

TEST_CASE("a pattern without a note has no gradient")
{
    Pattern pattern;
    CHECK(patterns::gradientOf(patterns::colouredPattern(pattern)).isNull());
    pattern.at({0, 4}) = Stop{};
    pattern.at({2, 16}) = PatternBreak{};
    CHECK(patterns::gradientOf(patterns::colouredPattern(pattern)).isNull());
}

// Says how long it takes. That has no limit here, because other programs can slow it down.
TEST_CASE("a full pattern has a gradient")
{
    using Clock = std::chrono::steady_clock;
    const auto pattern = fullPattern();
    patterns::gradientOf(patterns::colouredPattern(pattern)); // What is prepared once for all of them.

    constexpr int repeats = 200;
    int drawn = 0;
    const auto start = Clock::now();
    for (int i = 0; i < repeats; ++i)
        drawn += patterns::gradientOf(patterns::colouredPattern(pattern)).getWidth() > 0;
    const auto milliseconds = std::chrono::duration<double, std::milli>(Clock::now() - start).count() / repeats;
    MESSAGE("a gradient of ", tracksInPattern * stepCount, " notes takes ", milliseconds, " ms");
    CHECK(drawn == repeats);
}
