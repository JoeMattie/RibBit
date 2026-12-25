#include "app.h"
#include "grid/SlotMarks.h"
#include "patterns/PatternGradient.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>

using namespace iconsequence;
using patterns::ColouredPattern, patterns::NoteInColour;

namespace {
int largestDifference(juce::Colour one, juce::Colour other)
{
    return std::max({std::abs(one.getRed() - other.getRed()), std::abs(one.getGreen() - other.getGreen()),
                     std::abs(one.getBlue() - other.getBlue())});
}

std::optional<NoteInColour>& at(ColouredPattern& pattern, int track, int step)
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

NoteInColour inGrid(const Note& note)
{
    const auto colours = grid::noteColours(note.pitch, note.instrument);
    return {colours.fill, colours.border};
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
        NoteInColour colours;
    };
    const std::vector<Held> notes{
        {0, 0, 0, {juce::Colour{0xff006b4f}, juce::Colour{0xff00c08b}}},
        {0, 8, 8, {juce::Colour{0xff006b4f}, juce::Colour{0xff00c08b}}},
        {0, 16, 19, {juce::Colour{0xffc04be0}, juce::Colour{0xff19b5d8}}},
        {1, 4, 4, {juce::Colour{0xffff8f5a}, juce::Colour{0xffffd0f0}}},
        {1, 28, 31, {juce::Colour{0xff3d55e8}, juce::Colour{0xff8fb4ff}}},
        {2, 12, 12, {juce::Colour{0xfff2d23a}, juce::Colour{0xff303030}}},
        {3, 31, 31, {juce::Colour{0xffff4d9a}, juce::Colour{0xffe8e8e8}}},
    };
    ColouredPattern pattern;
    for (const auto& note : notes)
        for (int step = note.first; step <= note.last; ++step)
            at(pattern, note.track, step) = note.colours;
    return pattern;
}
} // namespace

TEST_CASE("a gradient has the colours that the calculation gives")
{
    // Worked out by another program, with the rule that is in PatternGradient.cpp.
    constexpr std::array columns{0, 1, 9, 17, 26, 32, 38, 49, 57, 64, 65};
    constexpr std::array lines{0, 1, 4, 12, 20, 28, 32, 33};
    constexpr std::array<std::array<juce::uint32, columns.size()>, lines.size()> expected{{
        {0xff168663, 0xff168663, 0xff4d8b6b, 0xff218666, 0xff8a80bb, 0xffa477dc, 0xffa576de, 0xff9478e1, 0xff6577ec,
         0xff5c77ee, 0xff5c77ee},
        {0xff118662, 0xff118662, 0xff518c6b, 0xff1a8664, 0xff8a80bb, 0xffa577dd, 0xffa576de, 0xff9378e1, 0xff6277ed,
         0xff5a77ef, 0xff5a77ef},
        {0xff098662, 0xff098562, 0xff709170, 0xff0e8662, 0xff8a80ba, 0xffa576dd, 0xffa576de, 0xff8d78e3, 0xff5a77ef,
         0xff5776f0, 0xff5776f0},
        {0xff769270, 0xff869573, 0xfffda58d, 0xff9d9879, 0xff9a8d94, 0xffa37dce, 0xffa478db, 0xff6e78ea, 0xff5476f0,
         0xff5476f0, 0xff5476f0},
        {0xffc09d82, 0xffc89e83, 0xffeba389, 0xffba9c66, 0xffae9a44, 0xffaa9763, 0xff9e88b4, 0xff737be6, 0xff687aeb,
         0xff797de6, 0xff7c7ee5},
        {0xffb89b83, 0xffbb9b83, 0xffc29c7e, 0xffb19a62, 0xffad9a50, 0xffa99767, 0xff9e8f9e, 0xffa184d3, 0xffe788bd,
         0xfffd87b3, 0xfffd87b3},
        {0xffb29984, 0xffb39984, 0xffb79a7e, 0xffae996b, 0xffab9862, 0xffa69577, 0xff9f8fa1, 0xffb387cb, 0xffee88b9,
         0xfffc87b3, 0xfffc88b4},
        {0xffb09985, 0xffb29984, 0xffb5997e, 0xffae986e, 0xffaa9867, 0xffa6957b, 0xff9f8ea2, 0xffb687c9, 0xffed88ba,
         0xfffb88b4, 0xfffb88b4},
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
    const std::vector<Pixel> expected{{0, 0, 0xff128662},   {66, 0, 0xffa577dd},   {131, 0, 0xff5b77ef},
                                      {2, 8, 0xff0b8662},   {35, 8, 0xff0e8662},   {66, 8, 0xffa576de},
                                      {118, 8, 0xff5876ef}, {131, 24, 0xff5476f0}, {52, 41, 0xffae9a44},
                                      {99, 41, 0xff767ce4}, {35, 58, 0xffb09a61},  {131, 58, 0xfffd87b3},
                                      {0, 65, 0xffb29984},  {66, 65, 0xffa5957d},  {131, 65, 0xfffc88b4}};
    const auto chip = drawnOnChip(someNotes());
    for (const auto& pixel : expected) {
        CAPTURE(pixel.x);
        CAPTURE(pixel.y);
        CHECK(largestDifference(chip.getPixelAt(pixel.x, pixel.y), juce::Colour{pixel.colour}) <= 5);
    }
}

TEST_CASE("an edge of a chip has no colour of the opposite edge, however small the chip is")
{
    const NoteInColour dark{juce::Colour{0xff101010}, juce::Colour{0xff101010}},
        light{juce::Colour{0xfff0f0f0}, juce::Colour{0xfff0f0f0}};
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

TEST_CASE("one note gives the whole chip one colour, a third of the way from its fill to its instrument")
{
    ColouredPattern pattern;
    at(pattern, 2, 20) = {juce::Colour{0xff000000}, juce::Colour{0xffffffff}};
    const auto chip = drawnOnChip(pattern);
    for (const juce::Point pixel : {juce::Point{0, 0}, juce::Point{131, 0}, juce::Point{84, 41}, juce::Point{131, 65}})
        CHECK(largestDifference(chip.getPixelAt(pixel.x, pixel.y), juce::Colour{0xff333333}) <= 1);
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

TEST_CASE("the colours are those of the grid, and only a pitch or an instrument changes them")
{
    const Note low{.pitch = Pitch{40}, .instrument = InstrumentNumber{3}};
    const Note high{.pitch = Pitch{90}, .instrument = InstrumentNumber{17}};
    Pattern pattern;
    pattern.at({1, 4}) = low;
    pattern.at({3, 31}) = high;
    const auto coloured = patterns::colouredPattern(pattern);
    CHECK(coloured[1][4] == inGrid(low));
    CHECK(coloured[3][31] == inGrid(high));

    const auto with = [&](const Note& note) {
        auto changed = pattern;
        changed.at({1, 4}) = note;
        return patterns::colouredPattern(changed);
    };
    CHECK(with({.pitch = low.pitch, .instrument = low.instrument, .velocity = Velocity{1}, .glide = true}) == coloured);
    CHECK(with({.pitch = Pitch{41}, .instrument = low.instrument}) != coloured);
    CHECK(with({.pitch = low.pitch, .instrument = InstrumentNumber{4}}) != coloured);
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
