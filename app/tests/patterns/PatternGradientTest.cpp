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

// Tracks from the top, with a letter for the colour of each slot that is filled, such as "aa.b".
using Letters = std::vector<std::pair<char, juce::uint32>>;
ColouredPattern colouredLike(const std::vector<std::string>& tracks, const Letters& colours)
{
    ColouredPattern pattern;
    for (size_t track = 0; track < tracks.size(); ++track)
        for (size_t step = 0; step < tracks[track].size(); ++step)
            for (const auto& [letter, colour] : colours)
                if (tracks[track][step] == letter)
                    pattern.at(track).at(step) = juce::Colour{colour};
    return pattern;
}

// This many slots in a row, from the top left on.
ColouredPattern firstSlots(int count, juce::Colour fill)
{
    ColouredPattern pattern;
    for (int slot = 0; slot < count; ++slot)
        at(pattern, slot / stepCount, slot % stepCount) = fill;
    return pattern;
}

double lightnessOf(juce::Colour colour) { return look::oklabOf(colour).lightness; }

double chromaOf(juce::Colour colour)
{
    const auto [lightness, a, b] = look::oklabOf(colour);
    return std::hypot(a, b);
}

// The largest difference between a pixel and the next one, across or down.
int largestStep(const juce::Image& chip)
{
    int largest = 0;
    for (int y = 1; y < chip.getHeight(); ++y)
        for (int x = 1; x < chip.getWidth(); ++x)
            largest = std::max({largest, largestDifference(chip.getPixelAt(x, y), chip.getPixelAt(x - 1, y)),
                                largestDifference(chip.getPixelAt(x, y), chip.getPixelAt(x, y - 1))});
    return largest;
}

// Two patterns of the test song. The letters are the notes, each up to the stop that ends it.
ColouredPattern longNotes()
{
    return colouredLike({"iiiiiiiiffffffffllllllllhhhhhhhh", "ffffffffbbbbbbbbiiiiiiiiaaaaaaaa",
                         "cccccccceeeeeeeeaaaaaaaadddddddd", "ggggggggkkkkkkkkeeeeeeeejjjjjjjj"},
                        {{'a', 0xff00aef0}, {'b', 0xff00b4c4}, {'c', 0xff00b6b1}, {'d', 0xff00ba81},
                         {'e', 0xff69b61f}, {'f', 0xff73a2ff}, {'g', 0xffa56f00}, {'h', 0xffaa93ff},
                         {'i', 0xffc588ff}, {'j', 0xffca5700}, {'k', 0xffe52f4e}, {'l', 0xffff769e}});
}
ColouredPattern shortNotes()
{
    return colouredLike({"b..ce.c.e..iiii.d..b.cb.c...ffff", "...j..n....g..j....n..o....m..o.",
                         "iebdgdbekiebabeiebdhjhdblfcadacf"},
                        {{'a', 0xff00e4f7}, {'b', 0xff00e6e0}, {'c', 0xff00eba5}, {'d', 0xff92d7ff},
                         {'e', 0xff94e358}, {'f', 0xffb2a600}, {'g', 0xffb7d0ff}, {'h', 0xffd1c8ff},
                         {'i', 0xffdb9500}, {'j', 0xffe0c3ff}, {'k', 0xffff7982}, {'l', 0xffff7f37},
                         {'m', 0xffffb9ef}, {'n', 0xffffbdcc}, {'o', 0xffffc1a4}});
}

constexpr juce::uint32 purple = 0xffe0c3ff, green = 0xff4a8900, amber = 0xffa56f00;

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

TEST_CASE("a chip has the colours that Louie approved")
{
    struct Approved {
        const char* name;
        ColouredPattern pattern;
        int filled;
        std::array<std::array<int, 3>, 5> colours; // Red, green and blue
    };
    constexpr std::array places{juce::Point{33, 16}, juce::Point{33, 49}, juce::Point{66, 33}, juce::Point{99, 16},
                                juce::Point{99, 49}};
    const std::vector<Approved> chips{
        {"one purple note, track 1 step 1", colouredLike({"a"}, {{'a', purple}}), 1,
         {{{81, 54, 107}, {68, 41, 93}, {67, 39, 91}, {63, 35, 87}, {62, 35, 86}}}},
        {"one green note, track 4 step 17", colouredLike({"", "", "", "................a"}, {{'a', green}}), 1,
         {{{21, 46, 0}, {25, 53, 0}, {25, 53, 0}, {21, 46, 0}, {25, 54, 0}}}},
        {"green kicks, track 1 steps 1 5 9 13", colouredLike({"a...a...a...a"}, {{'a', green}}), 4,
         {{{39, 77, 0}, {34, 69, 0}, {36, 72, 0}, {34, 69, 0}, {30, 62, 0}}}},
        {"amber held, track 2 steps 1-8", colouredLike({"", "aaaaaaaa"}, {{'a', amber}}), 8,
         {{{108, 71, 0}, {107, 70, 0}, {106, 69, 0}, {97, 63, 0}, {95, 62, 0}}}},
        {"every slot filled by long notes", longNotes(), 128,
         {{{120, 163, 243}, {163, 141, 73}, {93, 175, 202}, {178, 147, 236}, {121, 166, 113}}}},
        {"many short notes", shortNotes(), 58,
         {{{182, 211, 139}, {166, 206, 121}, {166, 212, 177}, {164, 217, 164}, {144, 209, 164}}}},
    };
    for (const auto& approved : chips) {
        CAPTURE(approved.name);
        CHECK(patterns::filledSlots(approved.pattern) == approved.filled);
        const auto chip = drawnOnChip(approved.pattern);
        for (size_t i = 0; i < places.size(); ++i) {
            CAPTURE(places[i].x);
            CAPTURE(places[i].y);
            const auto shown = chip.getPixelAt(places[i].x, places[i].y);
            CHECK(std::abs(shown.getRed() - approved.colours[i][0]) <= 3);
            CHECK(std::abs(shown.getGreen() - approved.colours[i][1]) <= 3);
            CHECK(std::abs(shown.getBlue() - approved.colours[i][2]) <= 3);
        }
    }
}

TEST_CASE("a gradient has the colours that the calculation gives")
{
    // Worked out by the program that drew the approved picture. With 13 filled slots, so partly dark. The first and
    // last of each are the border, which repeats the edge.
    constexpr std::array columns{0, 1, 2, 21, 41, 67, 91, 111, 131, 132, 133};
    constexpr std::array lines{0, 1, 2, 17, 34, 50, 65, 66, 67};
    constexpr std::array<std::array<juce::uint32, 9>, 7> inside{{
        {0xff03513a, 0xff04513a, 0xff215835, 0xff1e534c, 0xff8d33a6, 0xff8833a9, 0xff4e3ab5, 0xff313cb3, 0xff313cb3},
        {0xff04513a, 0xff05513a, 0xff245835, 0xff1e534c, 0xff8d33a6, 0xff8833a9, 0xff4d3ab5, 0xff313cb3, 0xff313cb3},
        {0xff3c5732, 0xff405832, 0xff835f2e, 0xff445b42, 0xff9137a3, 0xff8135ac, 0xff3a3cb4, 0xff2c3cb3, 0xff2c3cb3},
        {0xff965b22, 0xff985b24, 0xffb16333, 0xffa07d1d, 0xffa9636d, 0xff723ab1, 0xff3a3cb4, 0xff3d3db1, 0xff3d3db1},
        {0xff9c5820, 0xff9d5921, 0xffa86522, 0xffa78819, 0xffad7b31, 0xff7a3fae, 0xff793aa3, 0xff9e3985, 0xff9f3984},
        {0xff985517, 0xff985617, 0xffa0640f, 0xffa27e07, 0xffaa702b, 0xff8a3ca1, 0xffa23185, 0xffb6316d, 0xffb7316d},
        {0xff985517, 0xff985617, 0xffa0640e, 0xffa27d06, 0xffaa702b, 0xff8a3ca1, 0xffa23184, 0xffb6316d, 0xffb6316d},
    }};
    const auto gradient = patterns::gradientOf(someNotes());
    REQUIRE(gradient.getBounds() == juce::Rectangle{134, 68});
    for (size_t line = 0; line < lines.size(); ++line)
        for (size_t column = 0; column < columns.size(); ++column) {
            CAPTURE(columns[column]);
            CAPTURE(lines[line]);
            const auto& row = inside.at(std::clamp<size_t>(line, 1, inside.size()) - 1);
            const juce::Colour colour{row.at(std::clamp<size_t>(column, 1, row.size()) - 1)};
            CHECK(largestDifference(gradient.getPixelAt(columns[column], lines[line]), colour) <= 1);
        }
}

TEST_CASE("the gradient fills a chip from edge to edge")
{
    // From the same calculation. Each system enlarges an image in its own way, so they may differ a little.
    constexpr std::array across{0, 40, 66, 90, 131};
    constexpr std::array down{0, 33, 65};
    constexpr std::array<std::array<juce::uint32, across.size()>, down.size()> expected{{
        {0xff03513a, 0xff1e534c, 0xff8d33a6, 0xff8833a9, 0xff313cb3},
        {0xff965b22, 0xffa07d1d, 0xffa9636d, 0xff723ab1, 0xff3d3db1},
        {0xff985517, 0xffa27d06, 0xffaa702b, 0xff8a3ca1, 0xffb6316d},
    }};
    const auto chip = drawnOnChip(someNotes());
    for (size_t y = 0; y < down.size(); ++y)
        for (size_t x = 0; x < across.size(); ++x) {
            CAPTURE(across[x]);
            CAPTURE(down[y]);
            CHECK(largestDifference(chip.getPixelAt(across[x], down[y]), juce::Colour{expected[y][x]}) <= 3);
        }
}

TEST_CASE("an edge of a chip has no colour of the opposite edge, however small the chip is")
{
    const juce::Colour dark{0xff101010}, light{0xfff0f0f0};
    ColouredPattern lighterToTheRight, lighterDownwards;
    for (int track = 0; track < tracksInPattern; ++track)
        for (int step = 0; step < 4; ++step) {
            at(lighterToTheRight, track, step) = dark;
            at(lighterToTheRight, track, stepCount - 1 - step) = light;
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

TEST_CASE("a chip has no steps at any size")
{
    const auto oneNote = colouredLike({"a"}, {{'a', purple}});
    const auto kicks = colouredLike({"a...a...a...a"}, {{'a', green}});
    // On a page of 1280 x 800, normal and sharp, as large as the picture itself, and on a sharp screen of 6016 pixels.
    for (const auto& [width, forFewNotes, forMany] : {std::tuple{37, 4, 48}, {74, 2, 24}, {132, 2, 13}, {174, 2, 13}}) {
        CAPTURE(width);
        const juce::Point size{width, width / 2};
        CHECK(largestStep(drawnOnChip(oneNote, size)) <= forFewNotes);
        CHECK(largestStep(drawnOnChip(kicks, size)) <= forFewNotes);
        CHECK(largestStep(drawnOnChip(longNotes(), size)) <= forMany);
        CHECK(largestStep(drawnOnChip(shortNotes(), size)) <= forMany);
    }
}

TEST_CASE("one note gives the whole chip a dark shade of its hue, least dark around the note")
{
    ColouredPattern pattern;
    const juce::Colour fill{0xff73a2ff};
    at(pattern, 2, 4) = fill;
    const auto chip = drawnOnChip(pattern);
    const auto hueOf = [](juce::Colour colour) {
        const auto [lightness, a, b] = look::oklabOf(colour);
        return std::atan2(b, a);
    };
    const auto nearNote = chip.getPixelAt(18, 41);
    for (const auto pixel : {juce::Point{0, 0}, juce::Point{131, 0}, juce::Point{66, 33}, juce::Point{131, 65}}) {
        const auto colour = chip.getPixelAt(pixel.x, pixel.y);
        CHECK(lightnessOf(colour) < lightnessOf(nearNote));
        CHECK(lightnessOf(nearNote) < 0.6 * lightnessOf(fill));
        CHECK(std::abs(hueOf(colour) - hueOf(fill)) < 0.05);
        CHECK(chromaOf(colour) > 0.08);
    }
}

TEST_CASE("a chip is lighter with each filled slot, and has the full colour from 32 on")
{
    const juce::Colour fill{green};
    const auto middle = [&](int filled) { return drawnOnChip(firstSlots(filled, fill)).getPixelAt(66, 33); };
    double before = 0;
    for (const int filled : {1, 2, 4, 8, 16, 32}) {
        CAPTURE(filled);
        CHECK(lightnessOf(middle(filled)) > before + 0.02);
        before = lightnessOf(middle(filled));
    }
    CHECK(largestDifference(middle(31), fill) > 0);
    for (const int filled : {32, 33, 128}) {
        const auto chip = drawnOnChip(firstSlots(filled, fill));
        for (const juce::Point pixel : {juce::Point{0, 0}, juce::Point{66, 33}, juce::Point{131, 65}})
            CHECK(largestDifference(chip.getPixelAt(pixel.x, pixel.y), fill) <= 1);
    }
}

TEST_CASE("the brightness away from the notes goes from 0.2 for one filled slot to 1 for 32")
{
    for (const auto& [filled, brightness] :
         {std::pair{1, 0.2}, {2, 0.2723}, {4, 0.3560}, {16, 0.6813}, {32, 1.0}, {128, 1.0}}) {
        CAPTURE(filled);
        CHECK(patterns::brightnessWith(filled) == doctest::Approx(brightness).epsilon(0.001));
    }
}

TEST_CASE("a pattern with few notes of a nearly grey colour gets a nearly grey chip")
{
    const auto chromaOfChip = [](juce::uint32 fill) {
        return chromaOf(drawnOnChip(colouredLike({"a"}, {{'a', fill}})).getPixelAt(131, 65));
    };
    CHECK(chromaOfChip(0xffb4b4b4) < 0.005);
    CHECK(std::abs(chromaOfChip(0xff96909a) - 0.036) < 0.004); // The note itself has 0.016.
    CHECK(chromaOfChip(purple) > 0.08);
}

TEST_CASE("away from where two opposite hues meet, the chip is as colourful as they are")
{
    // C-1 and C-2, F-3 and F-4, A#5 and A-6.
    for (const auto& [left, right] : {std::pair{0xff4a8900, 0xffa252e4}, {0xff00b4c4, 0xffff7982},
                                      {0xffc4ccff, 0xffffc56f}}) {
        CAPTURE(left);
        const std::string track = "........aaaa........bbbb";
        const auto gradient =
            patterns::gradientOf(colouredLike({track, track, track, track}, {{'a', left}, {'b', right}}));
        const auto least = std::min(chromaOf(juce::Colour{left}), chromaOf(juce::Colour{right}));
        int greyer = 0;
        for (int x = 0; x < gradient.getWidth(); ++x)
            greyer += chromaOf(gradient.getPixelAt(x, gradient.getHeight() / 2)) < 0.9 * least ? 1 : 0;
        CHECK(greyer <= 20); // Of 134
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

TEST_CASE("a slot counts as filled when a note begins there, or sounds on there up to its stop")
{
    Pattern pattern;
    const auto filled = [&pattern] { return patterns::filledSlots(patterns::colouredPattern(pattern)); };
    CHECK(filled() == 0);
    pattern.at({1, 4}) = Note{};
    CHECK(filled() == 1);

    SUBCASE("the stop and all slots before it")
    {
        pattern.at({1, 9}) = Stop{};
        CHECK(filled() == 6);
        pattern.at({1, 9}) = Empty{};
        pattern.at({1, 5}) = Stop{};
        CHECK(filled() == 2);
    }
    SUBCASE("only for the last note before the stop")
    {
        pattern.at({1, 6}) = Note{};
        pattern.at({1, 9}) = Stop{};
        CHECK(filled() == 5);
        CHECK(colouredSlots(pattern, 1) == withDots("....#.####"));
    }
    SUBCASE("not for a stop that ends no note")
    {
        pattern.at({1, 2}) = Stop{};
        pattern.at({0, 9}) = Stop{};
        CHECK(filled() == 1);
        pattern.at({1, 6}) = Stop{};
        pattern.at({1, 8}) = Stop{};
        CHECK(filled() == 3);
    }
    SUBCASE("not across a pattern break, on whatever track it is")
    {
        pattern.at({1, 9}) = Stop{};
        for (const SlotPosition place : {SlotPosition{1, 7}, SlotPosition{3, 7}}) {
            pattern.at(place) = PatternBreak{};
            CHECK(filled() == 1);
            pattern.at(place) = Empty{};
        }
        pattern.at({3, 10}) = PatternBreak{};
        CHECK(filled() == 6);
    }
    SUBCASE("up to all 128")
    {
        for (int track = 0; track < tracksInPattern; ++track) {
            pattern.at({track, 0}) = Note{};
            pattern.at({track, stepCount - 1}) = Stop{};
        }
        pattern.at({1, 4}) = Empty{};
        CHECK(filled() == tracksInPattern * stepCount);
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
