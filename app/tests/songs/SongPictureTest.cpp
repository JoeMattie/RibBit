#include "../OtherSkin.h"
#include "SongRig.h"
#include "look/Look.h"
#include "patterns/PatternGradient.h"
#include "songs/Chip.h"
#include "songs/ColumnBox.h"
#include "songs/SongPicture.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <functional>
#include <iostream>
#include <thread>
#include <vector>

using namespace iconsequence;
using songs::digitShapes;
using songs::songPicture;
using songs::songPictureLayout;

namespace {
constexpr int largePicture = 468;
const juce::Colour emptyPlace{0xff101114};

int largestDifference(juce::Colour one, juce::Colour other)
{
    return std::max({std::abs(one.getRed() - other.getRed()), std::abs(one.getGreen() - other.getGreen()),
                     std::abs(one.getBlue() - other.getBlue())});
}

bool areSamePixels(const juce::Image& one, const juce::Image& other)
{
    if (one.getBounds() != other.getBounds())
        return false;
    for (int y = 0; y < one.getHeight(); ++y)
        for (int x = 0; x < one.getWidth(); ++x)
            if (one.getPixelAt(x, y) != other.getPixelAt(x, y))
                return false;
    return true;
}

// The pitches of twelve patterns, which all have different colours.
Pitch pitchOf(int pattern) { return Pitch{36 + pattern % 12}; }

// Fills each pattern with one note, and gives its instrument the same colour, so that the whole chip has that one.
void fillWithOneColourEach(Song& song)
{
    song.instruments.resize(12, song.instruments.front());
    for (auto& pattern : song.patterns) {
        const auto number = shownNumber(pattern.id);
        const auto index = number % 12;
        const auto colour = look::noteFill(pitchOf(number));
        song.instruments[static_cast<size_t>(index)].colour =
            OwnColour{colour.getRed(), colour.getGreen(), colour.getBlue()};
        for (int track = 0; track < tracksInPattern; ++track)
            for (int step = 0; step < stepCount; ++step)
                pattern.at({track, step}) = Note{.pitch = pitchOf(number), .instrument = InstrumentNumber{index + 1}};
    }
}

// Columns in which each chip has one colour. The third row is empty in every second column, and the last row in all.
Song colouredSong(int columnCount)
{
    std::vector<test::ColumnNumbers> columns;
    for (int place = 0; place < columnCount; ++place)
        columns.push_back({place % 12, (place + 5) % 12, place % 2 == 0 ? (place + 9) % 12 : -1, -1});
    auto song = test::songWithColumns(columns);
    fillWithOneColourEach(song);
    return song;
}

// Another pattern in each slot, with notes of many colours.
Song songOfDifferentPatterns(int columnCount)
{
    std::vector<test::ColumnNumbers> columns;
    for (int number = 0; number < columnCount * rowCount; number += rowCount)
        columns.push_back({number, number + 1, number + 2, number + 3});
    auto song = test::songWithColumns(columns);
    int number = 0;
    for (auto& pattern : song.patterns) {
        for (int track = 0; track < tracksInPattern; ++track)
            for (int step = 0; step < stepCount; step += 2)
                pattern.at({track, step}) = Note{.pitch = Pitch{Pitch::lowest + (step * 7 + track * 19 + number) % 85},
                                                 .instrument = InstrumentNumber{1}};
        ++number;
    }
    return song;
}

juce::Image pictureOf(const Song& song, int side = largePicture, float pixelsInUnit = 1.0f)
{
    const auto layout = songPictureLayout(static_cast<int>(song.order.size()), side, pixelsInUnit);
    return songPicture(song, layout, digitShapes(), *look::palette());
}

// Where a chip has its own colour: beside the number, and between the light above and the shade below.
juce::Colour colourOf(const juce::Image& picture, juce::Rectangle<int> slot)
{
    return picture.getPixelAt(slot.getX() + slot.getWidth() / 6, slot.getY() + slot.getHeight() * 2 / 5);
}

double fastest(const std::function<void()>& work)
{
    double best = 1e9;
    for (int round = 0; round < 3; ++round) {
        const auto start = std::chrono::steady_clock::now();
        work();
        const std::chrono::duration<double, std::milli> taken = std::chrono::steady_clock::now() - start;
        best = std::min(best, taken.count());
    }
    return best;
}
} // namespace

TEST_CASE("a song picture shows each column at its place, block under block, and black chips everywhere else")
{
    for (const int columns : {1, 4, 12, 13, 59, 60, 150}) {
        CAPTURE(columns);
        const auto song = colouredSong(columns);
        const auto layout = songPictureLayout(columns, largePicture, 1);
        const auto picture = songPicture(song, layout, digitShapes(), *look::palette());
        REQUIRE(picture.getBounds() == juce::Rectangle{largePicture, largePicture});
        for (int row = 0; row < layout.blocks * rowCount; ++row)
            for (int column = 0; column < layout.across; ++column) {
                const auto place = static_cast<size_t>(row / rowCount * layout.across + column);
                const auto pattern = place < song.order.size() ? song.order[place].at(row % rowCount) : std::nullopt;
                const auto expected = pattern ? look::noteFill(pitchOf(shownNumber(*pattern))) : emptyPlace;
                CAPTURE(place);
                CAPTURE(row);
                CHECK(largestDifference(colourOf(picture, layout.slotAt(column, row)), expected) <= 3);
            }
    }
}

TEST_CASE("an empty place in a song picture is a black chip with a soft shine, and all between the chips is black")
{
    // 13 columns leave places free at the end, and strips above and below.
    auto song = test::songWithColumns(std::vector<test::ColumnNumbers>(13, test::ColumnNumbers{-1, -1, -1, -1}));
    const auto layout = songPictureLayout(13, largePicture, 1);
    REQUIRE(layout.top > 20);
    const auto picture = songPicture(song, layout, digitShapes(), *look::palette());

    const auto slot = layout.slotAt(1, 1);
    const auto middle = slot.getCentreX();
    CHECK(colourOf(picture, slot) == emptyPlace);
    CHECK(picture.getPixelAt(middle, slot.getY() + 2).getBrightness() > emptyPlace.getBrightness() + 0.1f);
    CHECK(picture.getPixelAt(middle, slot.getBottom() - 3).getBrightness() < emptyPlace.getBrightness());
    CHECK(picture.getPixelAt(slot.getX(), slot.getCentreY()) == juce::Colours::black);
    CHECK(picture.getPixelAt(middle, slot.getY()) == juce::Colours::black);

    // The thin line: 18 percent white on the black of the chip.
    float brightest = 0;
    for (int y = slot.getCentreY(); y < slot.getBottom(); ++y)
        brightest = std::max(brightest, picture.getPixelAt(middle, y).getBrightness());
    CHECK(brightest == doctest::Approx(0.24).epsilon(0.08));

    // Nothing has a grey of the Pattern Grid, which are all a little blue.
    for (int y = 0; y < picture.getHeight(); ++y)
        for (int x = 0; x < picture.getWidth(); ++x) {
            const auto colour = picture.getPixelAt(x, y);
            REQUIRE(colour.getBlue() - colour.getRed() <= 4);
        }
}

TEST_CASE("what a song does not fill in its picture is plain black, the same on both sides")
{
    for (const int side : {156, 312, 468, 936})
        for (const int columns : {1, 2, 4, 11, 13, 32, 66, 150, 500}) {
            CAPTURE(side);
            CAPTURE(columns);
            const auto pixelsInUnit = side == 312 || side == 936 ? 2.0f : 1.0f;
            const auto layout = songPictureLayout(columns, side, pixelsInUnit);
            const auto picture = songPicture(colouredSong(columns), layout, digitShapes(), *look::palette());
            const auto last = layout.slotAt(layout.across - 1, layout.blocks * rowCount - 1);
            const auto filled = layout.slotAt(0, 0).getUnion(last);
            REQUIRE(picture.getBounds().contains(filled));
            CHECK(std::abs(filled.getX() - (side - filled.getRight())) <= 1);
            CHECK(std::abs(filled.getY() - (side - filled.getBottom())) <= 1);
            CHECK(picture.getPixelAt(last.getCentreX(), last.getCentreY()) != juce::Colours::black);

            int lightOutside = 0;
            for (int y = 0; y < side; ++y)
                for (int x = 0; x < side; ++x)
                    if (!filled.contains(x, y))
                        lightOutside += picture.getPixelAt(x, y) != juce::Colours::black;
            CHECK(lightOutside == 0);
        }
}

TEST_CASE("a pattern without notes keeps its grey chip and its number in a song picture")
{
    auto song = test::songWithColumns({{0}});
    song.patterns.front().slots = {};
    const auto picture = pictureOf(song);
    const auto layout = songPictureLayout(1, largePicture, 1);
    const auto slot = layout.slotAt(0, 0);
    CHECK(largestDifference(colourOf(picture, slot), look::colour::pattern) <= 1);
    int white = 0;
    for (int y = slot.getY(); y < slot.getCentreY(); ++y)
        for (int x = slot.getX(); x < slot.getRight(); ++x)
            white += picture.getPixelAt(x, y) == look::colour::textOnNote;
    CHECK(white > 100);
}

TEST_CASE("the picture of a song changes with the colour of an instrument, also when its chips are small")
{
    auto song = songOfDifferentPatterns(60);
    for (const int side : {largePicture, 156}) {
        CAPTURE(side);
        const auto layout = songPictureLayout(60, side, 1);
        const auto before = songPicture(song, layout, digitShapes(), *look::palette());
        auto other = song;
        other.instruments.front().colour = OwnColour{255, 0, 0};
        const auto after = songPicture(other, layout, digitShapes(), *look::palette());
        int most = 0;
        for (int y = 0; y < side; ++y)
            for (int x = 0; x < side; ++x)
                most = std::max(most, largestDifference(before.getPixelAt(x, y), after.getPixelAt(x, y)));
        CHECK(most > 15);
    }
}

TEST_CASE("pattern 4 at column 17 in row D reads 04 and looks the same as in the other rows")
{
    std::vector<test::ColumnNumbers> columns(60);
    columns[16] = {4, 4, 4, 4};
    const auto song = test::songWithColumns(columns);
    songs::SlotBox box;
    box.show({.slot = {16, 3}, .number = shownNumber(*song.order[16].at(3))});
    CHECK(box.getTitle() == "Column 17, row D, tracks 13 to 16, pattern 04");

    const auto picture = songs::songPictureForFile(song, digitShapes(), *look::palette());
    const auto layout = songPictureLayout(60, picture.getWidth(), 2);
    REQUIRE(layout.hasDetails);
    const auto chip = [&](int row) {
        return picture.getClippedImage(layout.slotAt(16 % layout.across, 16 / layout.across * rowCount + row));
    };
    for (int row = 0; row < 3; ++row)
        CHECK(areSamePixels(chip(row), chip(3)));
}

TEST_CASE("a chip in a song picture has the pixels of the chip in the Pattern Grid")
{
    const auto song = songOfDifferentPatterns(60);
    const patterns::SongSounds sounds{song};
    for (const int scale : {1, 2}) {
        CAPTURE(scale);
        const auto layout = songPictureLayout(60, largePicture * scale, static_cast<float>(scale));
        const auto picture = songPicture(song, layout, digitShapes(), *look::palette());
        for (const int row : {0, 1, 2, 7, 19}) {
            CAPTURE(row);
            const int column = row % layout.across;
            const auto place = static_cast<size_t>(row / rowCount * layout.across + column);
            REQUIRE(place < song.order.size());
            const auto id = *song.order[place].at(row % rowCount);

            songs::SlotBox box;
            songs::SlotFace face{.slot = {static_cast<int>(place), row % rowCount}, .number = shownNumber(id)};
            const auto colours = patterns::colouredPattern(*song.findPattern(id), sounds, *look::palette());
            const auto gradient = patterns::gradientOf(colours, juce::SoftwareImageType{});
            face.fill = patterns::fillWith(gradient, songs::SlotBox::chip());
            box.show(face);
            juce::Image inGrid{juce::Image::RGB, 39 * scale, 23 * scale, true, juce::SoftwareImageType{}};
            juce::Graphics g{inGrid};
            g.addTransform(juce::AffineTransform::scale(static_cast<float>(scale)));
            box.paint(g);

            const auto slot = layout.slotAt(column, row);
            REQUIRE(slot.getWidth() == inGrid.getWidth());
            REQUIRE(slot.getHeight() == inGrid.getHeight());
            int most = 0;
            for (int y = 0; y < slot.getHeight(); ++y)
                for (int x = 0; x < slot.getWidth(); ++x)
                    most = std::max(most, largestDifference(picture.getPixelAt(slot.getX() + x, slot.getY() + y),
                                                            inGrid.getPixelAt(x, y)));
            CHECK(most <= 1); // A place further right rounds some colours the other way.
        }
    }
}

TEST_CASE("each chip of a song picture has a darker edge on all sides, also in the longest song")
{
    // All chips are alike, so that only their shape makes a difference.
    auto alike = [](int columns) {
        auto song = test::songWithColumns(std::vector<test::ColumnNumbers>(static_cast<size_t>(columns), {0, 0, 0, 0}));
        fillWithOneColourEach(song);
        return song;
    };
    struct Case {
        int columns, side;
        float pixelsInUnit;
        float mostAcross, mostDown; // How bright the edge may be, as a share of the chip
    };
    for (const auto& [columns, side, pixelsInUnit, mostAcross, mostDown] :
         {Case{500, 156, 1, 0.75f, 0.75f}, Case{500, 312, 2, 0.6f, 0.5f}, Case{300, 156, 1, 0.75f, 0.75f},
          Case{60, 156, 1, 0.6f, 0.5f}, Case{28, 312, 2, 0.5f, 0.5f}}) {
        CAPTURE(columns);
        CAPTURE(side);
        const auto layout = songPictureLayout(columns, side, pixelsInUnit);
        REQUIRE_FALSE(layout.hasDetails);
        const auto picture = songPicture(alike(columns), layout, digitShapes(), *look::palette());
        const auto brightnessAt = [&](int x, int y) { return picture.getPixelAt(x, y).getBrightness(); };
        for (int place = 0; place < columns; ++place)
            for (int row = 0; row < rowCount; ++row) {
                const auto slot = layout.slotAt(place % layout.across, place / layout.across * rowCount + row);
                const auto x = slot.getX() + slot.getWidth() / 2, y = slot.getY() + (slot.getHeight() - 1) / 2;
                const auto inside = brightnessAt(x, y);
                REQUIRE(brightnessAt(slot.getRight() - 1, y) < mostAcross * inside);
                REQUIRE(brightnessAt(x, slot.getBottom() - 1) < mostDown * inside);
                // The other two edges are those of the chips beside it and above it.
                if (slot.getX() > 0)
                    REQUIRE(brightnessAt(slot.getX() - 1, y) < mostAcross * inside);
                if (slot.getY() > 0)
                    REQUIRE(brightnessAt(x, slot.getY() - 1) < mostDown * inside);
            }
    }
}

TEST_CASE("the gap and the corners of a small chip grow with it")
{
    const juce::Rectangle slot{10, 20, 9, 5};
    const auto large = songs::SmallChips{9.18f, 5.2f}.chipIn(slot), small = songs::SmallChips{4.59f, 2.6f}.chipIn(slot);
    CHECK(large.getPosition() == slot.toFloat().getPosition());
    CHECK(slot.toFloat().getRight() - large.getRight() == doctest::Approx(0.5).epsilon(0.01));
    CHECK(slot.toFloat().getBottom() - large.getBottom() == doctest::Approx(0.5).epsilon(0.01));
    CHECK(slot.toFloat().getRight() - small.getRight() == doctest::Approx(0.3).epsilon(0.01));
}

TEST_CASE("a song picture is the same each time, also when two other threads draw it at once")
{
    const auto song = songOfDifferentPatterns(13);
    const auto expected = pictureOf(song);
    CHECK(!expected.hasAlphaChannel());
    CHECK(expected.getPixelData()->createType()->getTypeID() == juce::SoftwareImageType{}.getTypeID());

    const auto layout = songPictureLayout(static_cast<int>(song.order.size()), largePicture, 1.0f);
    const auto digits = digitShapes();
    const auto palette = look::palette();
    std::vector<juce::Image> pictures(2);
    std::vector<std::thread> threads;
    for (auto& picture : pictures)
        threads.emplace_back([&] { picture = songPicture(song, layout, digits, *palette); });

    // This thread writes the same letters meanwhile, as the app does.
    juce::Image page{juce::Image::RGB, 200, 40, true, juce::SoftwareImageType{}};
    juce::Graphics g{page};
    for (int number = 0; number < 100; ++number) {
        g.setFont(look::font::label().boldened().withHeight(10.0f + static_cast<float>(number % 40)));
        g.drawText(songs::patternName(number), page.getBounds(), juce::Justification::centred, false);
    }
    for (auto& thread : threads)
        thread.join();
    for (const auto& picture : pictures)
        CHECK(areSamePixels(picture, expected));
    CHECK(areSamePixels(pictureOf(song), expected));
}

TEST_CASE("a song picture has the colours that it is given, whatever the app has by then")
{
    const auto song = songOfDifferentPatterns(13);
    const auto usual = pictureOf(song);
    const auto usualColours = look::palette();
    const test::SkinForATest skin{test::otherSkin()};
    CHECK_FALSE(areSamePixels(pictureOf(song), usual));
    const auto layout = songPictureLayout(static_cast<int>(song.order.size()), largePicture, 1.0f);
    CHECK(areSamePixels(songPicture(song, layout, digitShapes(), *usualColours), usual));
}

TEST_CASE("how long a song picture takes")
{
    struct Case {
        int columns, side;
        float pixelsInUnit;
    };
    for (const auto& [columns, side, pixelsInUnit] :
         {Case{60, 468, 1}, Case{60, 936, 2}, Case{500, 156, 1}, Case{500, 312, 2}}) {
        const auto song = columns == 60 ? songOfDifferentPatterns(columns) : colouredSong(columns);
        const auto milliseconds = fastest([&] { CHECK(pictureOf(song, side, pixelsInUnit).isValid()); });
        std::cout << "Found out: the picture of a song with " << columns << " columns and " << song.patterns.size()
                  << " different patterns takes " << juce::String{milliseconds, 1} << " ms at " << side << " x " << side
                  << "\n";
    }
}
