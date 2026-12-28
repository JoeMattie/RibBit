#include "../OtherSkin.h"
#include "app.h"
#include "look/Oklab.h"
#include "look/Skins.h"
#include "patterns/PatternGradient.h"
#include "synth/instruments/Presets.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <map>
#include <string_view>

using namespace iconsequence;
using patterns::ColouredPattern;
using patterns::NoteColours;
using patterns::SongSounds;

namespace {
int largestDifference(juce::Colour one, juce::Colour other)
{
    return std::max({std::abs(one.getRed() - other.getRed()), std::abs(one.getGreen() - other.getGreen()),
                     std::abs(one.getBlue() - other.getBlue())});
}

constexpr float notesOnly = 0; // As the strength of the instruments

std::optional<NoteColours>& at(ColouredPattern& pattern, int track, int step)
{
    return pattern.at(static_cast<size_t>(track)).at(static_cast<size_t>(step));
}

// A note whose instrument has no colour of its own.
NoteColours plain(juce::Colour note)
{
    return {note, note};
}

juce::Image gradientOfNotes(const ColouredPattern& pattern)
{
    return patterns::gradientOf(pattern, juce::NativeImageType{}, patterns::Fineness::full, notesOnly);
}

// On a chip of 132 x 66, twice as large as the one in the arranger on a sharp screen, or on a smaller one.
juce::Image onChip(const juce::Image& gradient, juce::Point<int> size)
{
    juce::Image chip{juce::Image::RGB, size.x, size.y, true};
    juce::Graphics g{chip};
    g.setFillType(patterns::fillWith(gradient, chip.getBounds().toFloat()));
    g.fillRect(chip.getBounds());
    return chip;
}
juce::Image drawnOnChip(const ColouredPattern& pattern, juce::Point<int> size = {132, 66})
{
    return onChip(patterns::gradientOf(pattern), size);
}
juce::Image notesOnChip(const ColouredPattern& pattern, juce::Point<int> size = {132, 66})
{
    return onChip(gradientOfNotes(pattern), size);
}

Instrument builtIn(std::string_view name)
{
    const auto& presets = builtInPresets();
    const auto found = std::ranges::find(presets, name, [](const Preset& each) { return each.sound.name; });
    REQUIRE(found != presets.end());
    return found->sound;
}

Instrument builtInWith(std::string_view name, const std::map<std::string, ControlValue>& settings)
{
    auto instrument = builtIn(name);
    for (const auto& [control, value] : settings)
        instrument.controls[control] = value;
    return instrument;
}

struct Speed {
    int tempo = 120, shuffle = 0;
};
constexpr std::array<Speed, 6> speeds{{{40, 0}, {120, 0}, {280, 0}, {40, 60}, {120, 60}, {280, 60}}};

SongSounds soundsAt(const Speed& speed, const std::vector<Instrument>& instruments)
{
    Song song;
    song.tempo = Tempo{speed.tempo};
    song.shuffle = Shuffle{speed.shuffle};
    song.instruments = instruments;
    return SongSounds{song};
}

// The letters are notes: a for instrument 1, b for 2 and so on, each with a pitch of its own. "/" is a stop and "|" a
// pattern break. Tracks count from the top.
using Tracks = std::vector<std::string>;
Pitch pitchOf(char letter) { return Pitch{60 + letter - 'a'}; }
Pattern patternOf(const Tracks& tracks)
{
    Pattern pattern;
    for (size_t track = 0; track < tracks.size(); ++track)
        for (size_t step = 0; step < tracks[track].size(); ++step) {
            auto& slot = pattern.slots.at(track).at(step);
            const auto sign = tracks[track][step];
            if (sign == '/')
                slot = Stop{};
            else if (sign == '|')
                slot = PatternBreak{};
            else if (sign != '.')
                slot = Note{.pitch = pitchOf(sign), .instrument = InstrumentNumber{1 + sign - 'a'}};
        }
    return pattern;
}

// Each slot of these tracks with the letter of the note that gives it its colour, without the empty ones at the end.
Tracks colouredSlots(const Tracks& tracks, const SongSounds& sounds)
{
    const auto coloured = patterns::colouredPattern(patternOf(tracks), sounds, *look::palette());
    Tracks shown;
    for (size_t track = 0; track < tracks.size(); ++track) {
        auto& slots = shown.emplace_back();
        for (const auto& colours : coloured.at(track)) {
            constexpr std::string_view letters = "abcdefghij";
            const auto letter = std::ranges::find_if(
                letters, [&](char each) { return colours && look::noteFill(pitchOf(each)) == colours->note; });
            slots += letter == letters.end() ? (colours ? '?' : '.') : *letter;
        }
        slots.erase(slots.find_last_not_of('.') + 1);
    }
    return shown;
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
                    pattern.at(track).at(step) = plain(juce::Colour{colour});
    return pattern;
}

// This many slots in a row, from the top left on.
ColouredPattern firstSlots(int count, juce::Colour fill)
{
    ColouredPattern pattern;
    for (int slot = 0; slot < count; ++slot)
        at(pattern, slot / stepCount, slot % stepCount) = plain(fill);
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
        juce::uint32 fill, instrument;
    };
    const std::vector<Held> notes{
        {0, 0, 0, 0xff006b4f, 0xff00cf99},   {0, 8, 8, 0xff006b4f, 0xff00cf99},   {0, 16, 19, 0xffc04be0, 0xff00caca},
        {1, 4, 4, 0xffff8f5a, 0xff00c5f5},   {1, 28, 31, 0xff3d55e8, 0xff7cbaff}, {2, 12, 12, 0xfff2d23a, 0xffaab0ff},
        {3, 31, 31, 0xffff4d9a, 0xffd5a1ff},
    };
    ColouredPattern pattern;
    for (const auto& note : notes)
        for (int step = note.first; step <= note.last; ++step)
            at(pattern, note.track, step) = {juce::Colour{note.fill}, juce::Colour{note.instrument}};
    return pattern;
}
} // namespace

// With the brightness of 2026-12-26, which is full from 26 filled slots on, and without the instruments.
TEST_CASE("the notes of a chip have the colours that Louie approved")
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
         {{{40, 79, 0}, {35, 71, 0}, {37, 74, 0}, {35, 71, 0}, {31, 65, 0}}}},
        {"amber held, track 2 steps 1-8", colouredLike({"", "aaaaaaaa"}, {{'a', amber}}), 8,
         {{{113, 74, 0}, {111, 73, 0}, {110, 72, 0}, {102, 67, 0}, {100, 65, 0}}}},
        {"every slot filled by long notes", longNotes(), 128,
         {{{120, 163, 243}, {163, 141, 73}, {93, 175, 202}, {178, 147, 236}, {121, 166, 113}}}},
        {"many short notes", shortNotes(), 58,
         {{{182, 211, 139}, {166, 206, 121}, {166, 212, 177}, {164, 217, 164}, {144, 209, 164}}}},
    };
    for (const auto& approved : chips) {
        CAPTURE(approved.name);
        CHECK(patterns::filledSlots(approved.pattern) == approved.filled);
        const auto chip = notesOnChip(approved.pattern);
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
    // Worked out by the program that drew the approved pictures. With 13 filled slots, so partly dark. The first and
    // last of each are the border, which repeats the edge.
    constexpr std::array columns{0, 1, 2, 21, 41, 67, 91, 111, 131, 132, 133};
    constexpr std::array lines{0, 1, 2, 17, 34, 50, 65, 66, 67};
    using Inside = std::array<std::array<juce::uint32, 9>, 7>;
    constexpr Inside notes{{
        {0xff04563d, 0xff05563d, 0xff235d39, 0xff205850, 0xff9537b0, 0xff9037b3, 0xff533ebe, 0xff3540bc, 0xff3540bc},
        {0xff05563d, 0xff06563d, 0xff275d38, 0xff205850, 0xff9537b0, 0xff9037b3, 0xff523ebe, 0xff3440bc, 0xff3440bc},
        {0xff415d36, 0xff455d35, 0xff8b6631, 0xff486146, 0xff993cad, 0xff8839b6, 0xff3e40be, 0xff2f41bc, 0xff2f41bc},
        {0xffa06226, 0xffa26227, 0xffbd6a38, 0xffab8620, 0xffb46a74, 0xff793fbb, 0xff3e40bd, 0xff4141bb, 0xff4141ba},
        {0xffa85f24, 0xffa86024, 0xffb46d26, 0xffb3921d, 0xffb98435, 0xff8144b8, 0xff803eac, 0xffa83e8d, 0xffa93d8d},
        {0xffa45d1b, 0xffa45d1b, 0xffad6d12, 0xffaf8809, 0xffb7792f, 0xff9341ab, 0xffac368d, 0xffc23675, 0xffc23675},
        {0xffa45d1a, 0xffa45d1a, 0xffac6d11, 0xffaf8707, 0xffb7782f, 0xff9341ab, 0xffad368d, 0xffc23575, 0xffc23575},
    }};
    constexpr Inside withInstruments{{
        {0xff04573e, 0xff05573e, 0xff235d39, 0xff205850, 0xff9439af, 0xff9038b3, 0xff533ebe, 0xff3540bc, 0xff3540bc},
        {0xff05573f, 0xff06583e, 0xff275d38, 0xff205850, 0xff943aaf, 0xff9038b3, 0xff523ebe, 0xff3440bc, 0xff3440bc},
        {0xff3f663f, 0xff43653e, 0xff8a6633, 0xff486348, 0xff934aab, 0xff873db5, 0xff3e41be, 0xff3043bc, 0xff3043bc},
        {0xffa06226, 0xffa16228, 0xffb96d40, 0xffaa8621, 0xffb46a74, 0xff793fbb, 0xff3e44be, 0xff4451bd, 0xff4551bd},
        {0xffa85f24, 0xffa86024, 0xffb46d26, 0xffb39223, 0xffb98436, 0xff8144b8, 0xff803eac, 0xffa83f8e, 0xffa83f8e},
        {0xffa45d1b, 0xffa45d1b, 0xffad6d12, 0xffaf8809, 0xffb7792f, 0xff9341ab, 0xffac368e, 0xffbb4c8b, 0xffbb4d8d},
        {0xffa45d1a, 0xffa45d1a, 0xffac6d11, 0xffaf8707, 0xffb7782f, 0xff9341ab, 0xffad368d, 0xffbb4c8b, 0xffba4e8d},
    }};
    const auto check = [&](const juce::Image& gradient, const Inside& inside, int tolerance) {
        REQUIRE(gradient.getBounds() == juce::Rectangle{134, 68});
        for (size_t line = 0; line < lines.size(); ++line)
            for (size_t column = 0; column < columns.size(); ++column) {
                CAPTURE(columns[column]);
                CAPTURE(lines[line]);
                const auto& row = inside.at(std::clamp<size_t>(line, 1, inside.size()) - 1);
                const juce::Colour colour{row.at(std::clamp<size_t>(column, 1, row.size()) - 1)};
                CHECK(largestDifference(gradient.getPixelAt(columns[column], lines[line]), colour) <= tolerance);
            }
    };
    SUBCASE("of the notes")
    {
        check(gradientOfNotes(someNotes()), notes, 1);
    }
    SUBCASE("with those of their instruments") // These are worked out at half the points each way.
    {
        check(patterns::gradientOf(someNotes()), withInstruments, 3);
    }
}

TEST_CASE("a note has its own colour above and that of its instrument below, and places without notes only show notes")
{
    // Long notes on tracks 1 and 3 in one colour, with an instrument of the opposite hue.
    const juce::Colour ofNotes{0xffe0607a}, ofInstrument{0xff20b090};
    ColouredPattern pattern;
    for (const int track : {0, 2})
        for (int step = 0; step < stepCount; ++step)
            at(pattern, track, step) = {ofNotes, ofInstrument};
    const auto chip = drawnOnChip(pattern), notes = notesOnChip(pattern);
    const auto isGreener = [](juce::Colour one, juce::Colour other) {
        return look::oklabOf(one).a < look::oklabOf(other).a - 0.05;
    };
    constexpr int slotHeight = 66 / tracksInPattern;
    for (const int track : {0, 2})
        for (const int x : {2, 66, 129}) {
            CAPTURE(track);
            CAPTURE(x);
            const auto above = chip.getPixelAt(x, track * slotHeight + 1);
            const auto below = chip.getPixelAt(x, track * slotHeight + slotHeight * 3 / 4);
            CHECK(isGreener(below, above));
            CHECK(isGreener(below, notes.getPixelAt(x, track * slotHeight + slotHeight * 3 / 4)));
        }
    // The lower half of the empty track 4, away from the notes.
    CHECK(largestDifference(chip.getPixelAt(66, 65), notes.getPixelAt(66, 65)) <= 1);
}

TEST_CASE("the same notes with another instrument give another chip, at every size")
{
    const auto with = [](int instrument) {
        Pattern pattern;
        for (int step = 0; step < stepCount; step += 2)
            pattern.at({1, step}) = Note{.pitch = Pitch{64}, .instrument = InstrumentNumber{instrument}};
        return patterns::colouredPattern(pattern, soundsAt({}, {builtIn("Kick"), builtIn("Kick"), builtIn("Kick")}),
                                         *look::palette());
    };
    using patterns::Fineness;
    for (const auto fineness : {Fineness::full, Fineness::small, Fineness::tiny}) {
        CAPTURE(fineness);
        const auto pictureWith = [&](int instrument) {
            return patterns::gradientOf(with(instrument), juce::SoftwareImageType{}, fineness);
        };
        const auto one = pictureWith(1), other = pictureWith(3);
        int most = 0;
        for (int y = 0; y < one.getHeight(); ++y)
            for (int x = 0; x < one.getWidth(); ++x)
                most = std::max(most, largestDifference(one.getPixelAt(x, y), other.getPixelAt(x, y)));
        CHECK(most > 5);
    }
}

TEST_CASE("the gradient fills a chip from edge to edge")
{
    // From the same calculation. Each system enlarges an image in its own way, so they may differ a little.
    constexpr std::array across{0, 40, 66, 90, 131};
    constexpr std::array down{0, 33, 65};
    constexpr std::array<std::array<juce::uint32, across.size()>, down.size()> expected{{
        {0xff04563d, 0xff205850, 0xff9537b0, 0xff9037b3, 0xff3540bc},
        {0xffa06226, 0xffab8620, 0xffb46a74, 0xff793fbb, 0xff4141ba},
        {0xffa45d1a, 0xffaf8707, 0xffb7782f, 0xff9341ab, 0xffc23575},
    }};
    const auto chip = notesOnChip(someNotes());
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
            at(lighterToTheRight, track, step) = plain(dark);
            at(lighterToTheRight, track, stepCount - 1 - step) = plain(light);
        }
    for (int step = 0; step < stepCount; ++step) {
        at(lighterDownwards, 0, step) = plain(dark);
        at(lighterDownwards, tracksInPattern - 1, step) = plain(light);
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
    struct Limits {
        int width, fewNotes, manyNotes, withInstruments;
    };
    // On a page of 1280 x 800, normal and sharp, as large as the picture itself, and on a sharp screen of 6016 pixels.
    // The colours change a little faster from the upper to the lower half of a note, as in the approved pictures.
    for (const auto& limits :
         {Limits{37, 4, 48, 52}, Limits{74, 2, 24, 27}, Limits{132, 2, 13, 15}, Limits{174, 2, 13, 15}}) {
        CAPTURE(limits.width);
        const juce::Point size{limits.width, limits.width / 2};
        for (const auto& pattern : {oneNote, kicks})
            CHECK(largestStep(drawnOnChip(pattern, size)) <= limits.fewNotes);
        for (const auto& pattern : {longNotes(), shortNotes()}) {
            CHECK(largestStep(notesOnChip(pattern, size)) <= limits.manyNotes);
            CHECK(largestStep(drawnOnChip(pattern, size)) <= limits.withInstruments);
        }
    }
}

TEST_CASE("one note gives the whole chip a dark shade of its hue, least dark around the note")
{
    ColouredPattern pattern;
    const juce::Colour fill{0xff73a2ff};
    at(pattern, 2, 4) = plain(fill);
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

TEST_CASE("a chip is lighter with each filled slot, and has the full colour from 26 on")
{
    const juce::Colour fill{green};
    const auto middle = [&](int filled) { return drawnOnChip(firstSlots(filled, fill)).getPixelAt(66, 33); };
    double before = 0;
    for (const int filled : {1, 2, 4, 8, 16, 26}) {
        CAPTURE(filled);
        CHECK(lightnessOf(middle(filled)) > before + 0.02);
        before = lightnessOf(middle(filled));
    }
    CHECK(largestDifference(middle(25), fill) > 1);
    for (const int filled : {26, 27, 128}) {
        const auto chip = drawnOnChip(firstSlots(filled, fill));
        for (const juce::Point pixel : {juce::Point{0, 0}, juce::Point{66, 33}, juce::Point{131, 65}})
            CHECK(largestDifference(chip.getPixelAt(pixel.x, pixel.y), fill) <= 1);
    }
}

TEST_CASE("the brightness away from the notes goes from 0.2 for one filled slot to 1 for 26")
{
    for (const auto& [filled, brightness] : {std::pair{1, 0.2}, {2, 0.2840}, {4, 0.3813}, {16, 0.7595}, {25, 0.9775},
                                             {26, 1.0}, {27, 1.0}, {128, 1.0}}) {
        CAPTURE(filled);
        CHECK(patterns::brightnessWith(filled) == doctest::Approx(brightness).epsilon(0.0002));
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
        const auto gradient = gradientOfNotes(colouredLike({track, track, track, track}, {{'a', left}, {'b', right}}));
        const auto least = std::min(chromaOf(juce::Colour{left}), chromaOf(juce::Colour{right}));
        int greyer = 0;
        for (int x = 0; x < gradient.getWidth(); ++x)
            greyer += chromaOf(gradient.getPixelAt(x, gradient.getHeight() / 2)) < 0.9 * least ? 1 : 0;
        CHECK(greyer <= 20); // Of 134
    }
}

TEST_CASE("a held note colours each slot until something cuts it off, and a stop has no colour")
{
    const std::string all(stepCount, 'a');
    for (const auto& speed : speeds) {
        CAPTURE(speed.tempo);
        CAPTURE(speed.shuffle);
        const auto sounds = soundsAt(speed, {builtIn("Square Lead"), builtIn("Hat")});
        const auto shown = [&](const Tracks& tracks) { return colouredSlots(tracks, sounds); };

        CHECK(shown({"a"}) == Tracks{all}); // The end of the pattern
        CHECK(shown({"....a"}) == Tracks{"...." + all.substr(4)});
        CHECK(shown({std::string(stepCount - 1, '.') + "a"}) == Tracks{std::string(stepCount - 1, '.') + "a"});
        CHECK(shown({"a..../"}) == Tracks{"aaaaa"});
        CHECK(shown({"a/"}) == Tracks{"a"});
        CHECK(shown({"a....b"}) == Tracks{"aaaaab"}); // The next note
        CHECK(shown({"a..a../"}) == Tracks{"aaaaaa"});
        CHECK(shown({"a....|"}) == Tracks{"aaaaa"});
        CHECK(shown({"a....", ".....|"}) == Tracks{"aaaaa", ""}); // A break ends all tracks.
        CHECK(shown({"a..|..a../"}) == Tracks{"aaa...aaa"}); // Notes after END count too.
        CHECK(shown({"a..a....a../", ".|...|"}) == Tracks{"a..aa...aaa", ""}); // A second break ends them as well.
        CHECK(shown({"b..../"}) == Tracks{"b"}); // It has faded before its stop.
        CHECK(shown({"/"}) == Tracks{""});
        CHECK(shown({"../..a../../"}) == Tracks{".....aaa"});
        CHECK(shown({"c"}) == Tracks{"c"}); // It has no instrument.
    }
}

TEST_CASE("a short Kick fills its own slot, and a longer one more, as the tempo and the shuffle have it")
{
    // With Sustain 0, a sound is at a tenth after its Attack of 1 ms and a third of its Decay.
    struct Row {
        Speed speed;
        size_t shortKick, longKick, longKickOnEvenStep; // On step 2, which begins late and is shorter with shuffle.
    };
    const std::vector<Row> rows{{{40, 0}, 1, 2, 2},  {{120, 0}, 1, 5, 5},  {{280, 0}, 3, 11, 11},
                                {{40, 60}, 1, 1, 2}, {{120, 60}, 1, 4, 5}, {{280, 60}, 3, 10, 11}};
    for (const auto& [speed, shortKick, longKick, longKickOnEvenStep] : rows) {
        CAPTURE(speed.tempo);
        CAPTURE(speed.shuffle);
        const auto sounds = soundsAt(speed, {builtIn("Kick"), builtInWith("Kick", {{"decay", 1700.0}})});
        const auto shown = colouredSlots({"a", "b", ".b"}, sounds);
        CHECK(shown[0] == std::string(shortKick, 'a'));
        CHECK(shown[1] == std::string(longKick, 'b'));
        CHECK(shown[2] == "." + std::string(longKickOnEvenStep, 'b'));
    }
}

TEST_CASE("each control of the envelope and the Length decide which slots a note fills")
{
    const std::string all(stepCount, 'a');
    const auto shown = [](const std::map<std::string, ControlValue>& settings) {
        return colouredSlots({"a"}, soundsAt({}, {builtInWith("New Sound", settings)})).front();
    };
    CHECK(shown({}) == all);
    CHECK(shown({{"release", 5000.0}}) == all);
    CHECK(shown({{"sustain", 0.0}}) == "a");
    CHECK(shown({{"sustain", 0.0}, {"decay", 1700.0}}) == "aaaaa");
    CHECK(shown({{"sustain", 5.0}, {"decay", 1700.0}}) == "aaaaaa");
    CHECK(shown({{"sustain", 20.0}, {"decay", 1700.0}}) == all);
    CHECK(shown({{"length_ms", 300.0}, {"release", 10.0}}) == "aa");
    CHECK(shown({{"length_ms", 300.0}, {"release", 1700.0}}) == "aaaaaaa");
    CHECK(shown({{"length_sync", "on"}, {"length_steps", "4_steps"}, {"release", 10.0}}) == "aaaa");
    CHECK(shown({{"length_sync", "on"}, {"length_ms", 300.0}}) == all);
    // Its own slot counts, and then none until it is loud enough.
    CHECK(shown({{"attack", 5000.0}}) == "a..." + all.substr(4));
}

TEST_CASE("the examples of the picture that Louie approved, with the sounds of the app")
{
    struct Example {
        const char* name;
        std::string_view sound;
        std::string track;
        int filled;
        double brightness;
    };
    const std::vector<Example> examples{
        {"1 bell", "Toy Bell", "...a", 4, 0.3813},
        {"2 kicks", "Kick", "a...............a", 2, 0.2840},
        {"4 kicks", "Kick", "a.......a.......a...........a", 4, 0.3813},
        {"6 bells", "Toy Bell", "................a.a.a.a.a...a", 16, 0.7595},
        {"8 toms", "Kick", "........................aaaaaaaa", 8, 0.5282},
        {"1 held note with a stop", "Round Bass", "a....../", 7, 0.4946},
        {"a lead with 12 notes", "Square Lead", "a..aa.a.a..a../.a..a.aa.a...a../", 29, 1.0},
        {"1 held note that rings to the end", "Round Bass", "a", 32, 1.0},
    };
    for (const auto& example : examples) {
        CAPTURE(example.name);
        const auto coloured = patterns::colouredPattern(patternOf({example.track}),
                                                        soundsAt({}, {builtIn(example.sound)}), *look::palette());
        const auto filled = patterns::filledSlots(coloured);
        CHECK(filled == example.filled);
        CHECK(patterns::brightnessWith(filled) == doctest::Approx(example.brightness).epsilon(0.0002));
    }
}

TEST_CASE("up to all 128 slots fill")
{
    const auto sounds = soundsAt({}, {builtIn("Square Lead")});
    CHECK(patterns::filledSlots(patterns::colouredPattern(patternOf({"a", "a", "a", "a"}), sounds, *look::palette())) ==
          128);
    CHECK(patterns::filledSlots(patterns::colouredPattern(patternOf({}), sounds, *look::palette())) == 0);
}

TEST_CASE("the colours are those of the notes in the grid, and only these and how long a note rings change them")
{
    std::vector<Instrument> instruments{builtIn("Kick"), builtInWith("Kick", {{"cutoff", 900.0}, {"volume", 0.5}}),
                                        builtIn("Cymbal")};
    instruments[1].colour = OwnColour{200, 40, 90};
    const auto sounds = soundsAt({}, instruments);
    const Note low{.pitch = Pitch{40}}, high{.pitch = Pitch{90}, .instrument = InstrumentNumber{2}};
    Pattern pattern;
    pattern.at({1, 4}) = low;
    pattern.at({3, 31}) = high;
    const auto coloured = patterns::colouredPattern(pattern, sounds, *look::palette());
    CHECK(coloured[1][4] == NoteColours{look::noteFill(low.pitch), look::instrumentColour(1)});
    CHECK(coloured[3][31] == NoteColours{look::noteFill(high.pitch), juce::Colour{200, 40, 90}});

    const auto with = [&](const Note& note) {
        auto changed = pattern;
        changed.at({1, 4}) = note;
        return patterns::colouredPattern(changed, sounds, *look::palette());
    };
    CHECK(with({.pitch = low.pitch, .velocity = Velocity{1}, .glide = true}) == coloured);
    const auto withOther = with({.pitch = low.pitch, .instrument = InstrumentNumber{2}});
    CHECK(withOther[1][4] == NoteColours{look::noteFill(low.pitch), juce::Colour{200, 40, 90}});
    CHECK(patterns::filledSlots(withOther) == patterns::filledSlots(coloured));
    CHECK(patterns::filledSlots(with({.pitch = low.pitch, .instrument = InstrumentNumber{3}})) >
          patterns::filledSlots(coloured));
    CHECK(with({.pitch = low.pitch, .instrument = InstrumentNumber{99}})[1][4]->instrument ==
          look::instrumentColour(99)); // The song does not have it.
    CHECK(with({.pitch = Pitch{41}}) != coloured);
}

TEST_CASE("the colours come from the skin that is given, but not the one that somebody chose for an instrument")
{
    std::vector<Instrument> instruments{builtIn("Kick"), builtIn("Kick")};
    instruments[1].colour = OwnColour{200, 40, 90};
    const auto sounds = soundsAt({}, instruments);
    Pattern pattern;
    pattern.at({0, 0}) = Note{.pitch = Pitch{40}};
    pattern.at({1, 0}) = Note{.pitch = Pitch{40}, .instrument = InstrumentNumber{2}};
    const look::Palette other{test::otherSkin()};
    REQUIRE(other.instrumentColour(1) != look::instrumentColour(1));
    const auto coloured = patterns::colouredPattern(pattern, sounds, other);
    CHECK(coloured[0][0] == NoteColours{other.noteFill(Pitch{40}), other.instrumentColour(1)});
    CHECK(coloured[1][0] == NoteColours{other.noteFill(Pitch{40}), juce::Colour{200, 40, 90}});
}

TEST_CASE("with the instrument in the notes, a chip has the mixed colours of the grid")
{
    std::vector<Instrument> instruments{builtIn("Kick"), builtIn("Kick")};
    instruments[1].colour = OwnColour{200, 40, 90};
    Pattern pattern;
    pattern.at({0, 0}) = Note{.pitch = Pitch{40}};
    pattern.at({1, 0}) = Note{.pitch = Pitch{40}, .instrument = InstrumentNumber{2}};
    const look::Palette palette{look::withInstrumentInNotes({}, true)};
    const auto coloured = patterns::colouredPattern(pattern, soundsAt({}, instruments), palette);
    const juce::Colour first = palette.instrumentColour(1), second{200, 40, 90};
    CHECK(coloured[0][0] == NoteColours{palette.noteFill(Pitch{40}, first), first});
    CHECK(coloured[1][0] == NoteColours{palette.noteFill(Pitch{40}, second), second});
    CHECK(coloured[0][0]->note != coloured[1][0]->note);
}

TEST_CASE("patterns look alike in songs with the same tempo, shuffle, envelopes, instrument colours and arpeggios")
{
    const std::vector<Instrument> instruments{builtIn("Kick"), builtIn("Round Bass")};
    const auto one = soundsAt({120, 20}, instruments);
    CHECK(patterns::patternsLookAlike(one, soundsAt({120, 20}, instruments)));
    CHECK_FALSE(patterns::patternsLookAlike(one, soundsAt({121, 20}, instruments)));
    CHECK_FALSE(patterns::patternsLookAlike(one, soundsAt({120, 21}, instruments)));
    CHECK_FALSE(patterns::patternsLookAlike(one, soundsAt({120, 20}, {builtIn("Kick")})));
    auto recoloured = instruments;
    recoloured[1].colour = OwnColour{1, 2, 3};
    CHECK_FALSE(patterns::patternsLookAlike(one, soundsAt({120, 20}, recoloured)));

    // Whoever adds a control that moves a tail hears of it here, because the group will be the Envelope. The pitches of
    // the arpeggiator say nothing here, because it is off. Its Speed does, because arp notes use it.
    for (const auto& control : controlTable()) {
        CAPTURE(control.id);
        auto turned = instruments;
        const auto other = control.defaultValue == control.lowest ? control.highest : control.lowest;
        turned[1].controls[std::string(control.id)] = toStore(control, other);
        CHECK(patterns::patternsLookAlike(one, soundsAt({120, 20}, turned)) ==
              (control.group != "Envelope" && control.control != Control::arpeggio &&
               control.control != Control::arpeggioSpeed));
    }

    const auto withOscillator = [&](const ControlValues& oscillator) {
        auto more = instruments;
        more[1].otherOscillators[1] = oscillator;
        return soundsAt({120, 20}, more);
    };
    const auto two = withOscillator({{"release", 900.0}});
    CHECK_FALSE(patterns::patternsLookAlike(one, two));
    CHECK_FALSE(patterns::patternsLookAlike(two, one));
    CHECK_FALSE(patterns::patternsLookAlike(two, withOscillator({{"release", 800.0}})));
    CHECK(patterns::patternsLookAlike(two, withOscillator({{"release", 900.0}, {"tune", 7.0}})));
    CHECK(patterns::patternsLookAlike(one, withOscillator({{"release", 900.0}, {"oscillator", "off"}})));
}

TEST_CASE("a pattern without a note has no gradient")
{
    Pattern pattern;
    CHECK(patterns::gradientOf(patterns::colouredPattern(pattern, {}, *look::palette())).isNull());
    pattern.at({0, 4}) = Stop{};
    pattern.at({2, 16}) = PatternBreak{};
    CHECK(patterns::gradientOf(patterns::colouredPattern(pattern, {}, *look::palette())).isNull());
}

// Says how long it takes. That has no limit here, because other programs can slow it down.
TEST_CASE("a full pattern has a gradient")
{
    using Clock = std::chrono::steady_clock;
    const auto pattern = fullPattern();
    const auto coloured = patterns::colouredPattern(pattern, {}, *look::palette());
    patterns::gradientOf(coloured); // What is prepared once for all of them.

    constexpr int repeats = 200;
    int drawn = 0;
    const auto start = Clock::now();
    for (int i = 0; i < repeats; ++i)
        drawn += patterns::gradientOf(coloured).getWidth() > 0;
    const auto milliseconds = std::chrono::duration<double, std::milli>(Clock::now() - start).count() / repeats;
    MESSAGE("a gradient of ", tracksInPattern * stepCount, " notes takes ", milliseconds, " ms");
    CHECK(drawn == repeats);
}

TEST_CASE("a gradient with fewer points looks the same on a small chip")
{
    using patterns::Fineness;
    struct Chip {
        Fineness fineness;
        juce::Point<int> size;
        int mostDifference; // Of 255, with many notes of any pitch, which is the worst case
    };
    for (const auto& [fineness, size, mostDifference] :
         {Chip{Fineness::small, {26, 15}, 14}, Chip{Fineness::small, {9, 5}, 20}, Chip{Fineness::tiny, {5, 3}, 36}})
        for (const int notes : {1, 6, 40, 128}) {
            CAPTURE(size.x);
            CAPTURE(notes);
            ColouredPattern pattern;
            for (int note = 0; note < notes; ++note)
                at(pattern, note * 5 % 4, note * 37 % 32) = {look::noteFill(Pitch{Pitch::lowest + note * 11 % 60}),
                                                             look::instrumentColour(1 + note % 4)};
            const auto draw = [&](Fineness wanted, juce::Point<int> pixels) {
                juce::Image chip{juce::Image::RGB, pixels.x, pixels.y, true, juce::SoftwareImageType{}};
                juce::Graphics g{chip};
                g.setFillType(patterns::fillWith(patterns::gradientOf(pattern, juce::SoftwareImageType{}, wanted),
                                                 chip.getBounds().toFloat()));
                g.fillRect(chip.getBounds());
                return chip;
            };
            constexpr int finer = 8; // So that each pixel has the average of all points there.
            const auto coarse = draw(fineness, size), full = draw(Fineness::full, size * finer);
            int most = 0;
            for (int y = 0; y < size.y; ++y)
                for (int x = 0; x < size.x; ++x) {
                    std::array<int, 3> sum{};
                    for (int part = 0; part < finer * finer; ++part) {
                        const auto one = full.getPixelAt(x * finer + part % finer, y * finer + part / finer);
                        sum[0] += one.getRed(), sum[1] += one.getGreen(), sum[2] += one.getBlue();
                    }
                    const auto share = [](int all) { return static_cast<juce::uint8>(all / (finer * finer)); };
                    const juce::Colour average{share(sum[0]), share(sum[1]), share(sum[2])};
                    most = std::max(most, largestDifference(coarse.getPixelAt(x, y), average));
                }
            CHECK(most <= mostDifference);
        }
}
