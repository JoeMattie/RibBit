#include "../OtherSkin.h"
#include "Drawing.h"
#include "TestGrid.h"
#include "grid/ChordLine.h"
#include "grid/KeptPictures.h"
#include "grid/SlotMarks.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <set>
#include <vector>

using namespace iconsequence;
using grid::GridPicture;

namespace {
constexpr std::array everyScale{0.75f, 1.0f, 1.5f, 2.0f, 3.0f}; // From the smallest window, 960 x 600, to a 4K screen.
constexpr SlotPosition place{7, 9};
constexpr int itsInstrument = 6;
const grid::GridLayout places{layout::areaBounds().grid.withZeroOrigin()};

ArpPitches chord(const std::vector<int>& semitones)
{
    ArpPitches pitches;
    for (size_t at = 0; at < semitones.size(); ++at)
        pitches.set(at, semitones[at]);
    return pitches;
}

const std::vector<int> majorChord{0, 4, 7}, minorChord{0, 3, 7}, seventh{0, 3, 7, 10}, belowItsKey{-5, 0, 4},
    wide{-84, 0, 84};

GridPicture pictureOf(const std::vector<int>& semitones, int velocity = Velocity::highest, int pitch = 60)
{
    Note note{.pitch = Pitch{pitch}, .instrument = InstrumentNumber{itsInstrument}, .velocity = Velocity{velocity}};
    if (!semitones.empty())
        note.arp = chord(semitones);
    GridPicture picture{.slots = {}, .cursor = {0, 0}, .selection = SlotRect::single({0, 0})};
    picture.slots.at(place) = note;
    return picture;
}

// Where the face of that note is, in pixels.
juce::Rectangle<float> faceOf(int velocity, float scale)
{
    const auto lip = 0.75f + 5.5f * static_cast<float>(velocity - 1) / 126.0f;
    const grid::Pixels pixels{.perUnit = scale, .origin = {}};
    return grid::RaisedKey{places.slot(place).reduced(grid::noteMargin), lip, pixels}.face * scale;
}

bool isWhite(juce::Colour colour)
{
    return colour.getBrightness() > 0.8f && colour.getSaturation() < 0.15f;
}

// Reads the marks from the lowest row of pixels that they reach. A dash is wider than a dot.
std::string readMarks(const juce::Image& image, juce::Rectangle<float> face, float scale)
{
    const auto y = juce::roundToInt(face.getY() + 10.6f * scale) + std::max(2, juce::roundToInt(2 * scale)) - 1;
    std::vector<juce::Colour> row;
    for (auto x = juce::roundToInt(face.getX() + scale); x < juce::roundToInt(face.getRight() - scale); ++x)
        row.push_back(image.getPixelAt(x, y));
    std::vector<int> widths;
    auto from = std::ranges::find_if(row, isWhite);
    while (from != row.end()) {
        const auto to = std::find_if_not(from, row.end(), isWhite);
        widths.push_back(static_cast<int>(to - from));
        from = std::find_if(to, row.end(), isWhite);
        if (from != row.end()) // All marks are on whole pixels, so there is nothing between white and dark.
            CHECK(std::all_of(to, from, [](juce::Colour colour) { return colour.getBrightness() < 0.5f; }));
    }
    std::string marks;
    for (const auto width : widths)
        marks += width == std::ranges::max(widths) ? '-' : '.';
    return marks;
}
} // namespace

TEST_CASE("the marks of a chord have a dash for each pitch and a dot for each semitone between them")
{
    const auto marks = [](const std::vector<int>& semitones) { return grid::marksOf(chord(semitones)); };
    CHECK(marks(majorChord) == "...-..-");
    CHECK(marks(minorChord) == "..-...-");
    CHECK(marks({0, 12}) == "...........-");
    CHECK(marks({3, 8}) == "..-....-");         // The pitch in the name does not sound.
    CHECK(marks(belowItsKey) == "-....-...-");  // From the lowest pitch, and the one in the name has a dash too.
    CHECK(marks({7, 0, 4, 7, 0}) == "...-..-"); // Neither the order nor a pitch that is there twice shows.
    for (const auto& onePitch : {std::vector<int>{}, {0}, {7}, {5, 5, 5}})
        CHECK(marks(onePitch).empty());
}

TEST_CASE(
    "a note with a chord of its own shows its marks at every size, however loud it is and whether or not Arp is on")
{
    for (const auto scale : everyScale)
        for (const auto velocity : {127, 90, 40, 1})
            for (const auto hasArp : {false, true})
                for (const auto& semitones : {majorChord, minorChord}) {
                    CAPTURE(scale);
                    CAPTURE(velocity);
                    CAPTURE(hasArp);
                    auto picture = pictureOf(semitones, velocity);
                    if (hasArp)
                        picture.arps[itsInstrument - 1] = {0};
                    const auto image = test::drawGrid(picture, scale);
                    CHECK(readMarks(image, faceOf(velocity, scale), scale) == grid::marksOf(chord(semitones)));
                }
    for (const auto scale : {1.0f, 1.5f, 2.0f, 3.0f}) // In the smallest window, there is no room for these dots.
        for (const auto& semitones : {seventh, belowItsKey}) {
            CAPTURE(scale);
            const auto image = test::drawGrid(pictureOf(semitones), scale);
            CHECK(readMarks(image, faceOf(127, scale), scale) == grid::marksOf(chord(semitones)));
        }
}

TEST_CASE("a chord of a single pitch leaves the note as it was")
{
    for (const auto scale : everyScale)
        CHECK(test::largestDifference(test::drawGrid(pictureOf({0, 0}), scale), test::drawGrid(pictureOf({}), scale)) ==
              0);
}

TEST_CASE("the marks of a chord stay on the face, however wide it is")
{
    for (const auto scale : everyScale)
        for (const auto& semitones : {majorChord, wide}) {
            CAPTURE(scale);
            auto with = test::drawGrid(pictureOf(semitones), scale), without = test::drawGrid(pictureOf({}), scale);
            for (auto* image : {&with, &without}) {
                juce::Graphics g{*image};
                g.setColour(juce::Colours::black);
                g.fillRect(faceOf(127, scale).getSmallestIntegerContainer());
            }
            CHECK(test::largestDifference(with, without) == 0);
        }
}

TEST_CASE("the marks of a chord are the same in every skin, also right after a change of the skin")
{
    for (const auto scale : everyScale)
        for (const auto& semitones : {std::vector{0, 4, 7, 12, 16}, wide}) {
            CAPTURE(scale);
            CAPTURE(semitones.size());
            const auto picture = pictureOf(semitones);
            const auto face = faceOf(127, scale);
            const auto whitePixels = [&] { // In the upper row of the line, which only the pitches reach.
                const auto image = test::drawGrid(picture, scale);
                const auto y = juce::roundToInt(face.getY() + 10.6f * scale);
                std::vector<int> found;
                for (auto x = juce::roundToInt(face.getX() + scale); x < juce::roundToInt(face.getRight() - scale); ++x)
                    if (isWhite(image.getPixelAt(x, y)))
                        found.push_back(x);
                return found;
            };
            const auto usual = whitePixels();
            CHECK_FALSE(usual.empty());
            {
                const test::SkinForATest other{test::otherSkin()};
                CHECK(whitePixels() == usual);
                test::drawGrid(picture, 5.0f); // Another size, so that no picture from before is left.
                CHECK(whitePixels() == usual);
            }
            CHECK(whitePixels() == usual);
        }
}

TEST_CASE("a name stands clear above the marks")
{
    constexpr float scale = 4.0f;
    for (int pitch = Pitch::lowest; pitch <= Pitch::highest; ++pitch) {
        CAPTURE(pitch);
        const auto image = test::drawGrid(pictureOf(majorChord, 127, pitch), scale);
        const auto face = faceOf(127, scale);
        const auto y = juce::roundToInt(face.getY() + 10.3f * scale);
        for (auto x = juce::roundToInt(face.getX() + scale); x < juce::roundToInt(face.getRight() - scale); ++x)
            CHECK_FALSE(isWhite(image.getPixelAt(x, y)));
    }
}

TEST_CASE("only so many pictures of parts of keys are kept, and the ones in use stay")
{
    grid::KeptPictures<int> kept;
    const juce::Image page{juce::Image::ARGB, 64, 64, true};
    juce::Graphics g{page};
    const grid::Pixels pixels;
    const grid::RaisedKey key{{1.0f, 1.0f, 37.0f, 21.0f}, 6.25f, pixels};
    std::multiset<int> made;
    const auto draw = [&](int kind) {
        kept.draw(g, key, pixels, kind, [&](juce::Point<float>) {
            made.insert(kind);
            return grid::PartOfKey{juce::Image{juce::Image::ARGB, 1, 1, true}, {}};
        });
    };
    const auto many = static_cast<int>(kept.enoughForGrid);
    for (int kind = 0; kind < 5 * many; ++kind) {
        draw(kind);
        draw(-1); // In use all the time.
        CHECK(kept.count() <= kept.most);
    }
    CHECK(made.count(-1) == 1);
    const auto before = made.size();
    for (int round = 0; round < 3; ++round) // A grid full of different ones.
        for (int kind = 10 * many; kind < 11 * many; ++kind)
            draw(kind);
    CHECK(made.size() == before + kept.enoughForGrid);
}

TEST_CASE("pictures of the marks of chords")
{
    const std::array<std::vector<int>, 8> chords{std::vector<int>{}, majorChord,        minorChord,         seventh,
                                                 belowItsKey,        {0, 3, 7, 10, 14}, {0, 7, 12, 16, 24}, wide};
    GridPicture picture{.slots = {}, .cursor = {2, 2}, .selection = SlotRect::single({2, 2})};
    picture.arps[2] = {0, 4, 7}; // Instrument 3 has Arp on.
    for (int track = 0; track < 6; ++track)
        for (int step = 0; step < 16; ++step) {
            Note note{.pitch = Pitch{36 + 13 * track + step % 5},
                      .instrument = InstrumentNumber{track % 2 == 0 ? 3 : 1},
                      .velocity = Velocity{127 - 25 * track},
                      .glide = step >= 8};
            if (const auto& semitones = chords[static_cast<size_t>(step % 8)]; !semitones.empty())
                note.arp = chord(semitones);
            picture.slots.at({track, step}) = note;
        }
    for (const auto scale : {0.75f, 1.0f, 2.0f, 4.0f}) {
        const auto part = (places.slot({0, 0}).getUnion(places.slot({5, 15})) * scale).toNearestInt();
        test::keepToLookAt(test::drawGrid(picture, scale).getClippedImage(part), "chord-lines-" + juce::String{scale});
    }
}
