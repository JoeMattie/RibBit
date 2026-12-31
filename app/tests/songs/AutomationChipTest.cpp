// The chip of a pattern with automation notes is of clear glass, all of it or a part.

#include "../Contrast.h"
#include "../OtherSkin.h"
#include "SongRig.h"
#include "look/Palette.h"
#include "look/Skins.h"
#include "patterns/GlassChip.h"
#include "songs/Chip.h"
#include "songs/ColumnBox.h"
#include "songs/SongPicture.h"

#include "core/edit/AutomationCommands.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <vector>

using namespace iconsequence;
using patterns::glassWith;
using patterns::PatternGlass;
using patterns::PatternMetal;

namespace {
const juce::Colour grey{0xff808080};
const juce::Rectangle<int> sharp{74, 42}; // A chip on a sharp screen

float brightnessAt(const juce::Image& image, int x, int y)
{
    return image.getPixelAt(x, y).getPerceivedBrightness();
}

// The chip alone, without a number.
juce::Image chipWith(PatternGlass glass, PatternMetal metal = {}, juce::Colour fill = grey, juce::Colour behind = grey)
{
    juce::Image image{juce::Image::ARGB, sharp.getWidth(), sharp.getHeight(), true, juce::SoftwareImageType{}};
    juce::Graphics g{image};
    auto tools = songs::ChipTools::with<juce::SoftwareImageType>(songs::digitShapes());
    songs::paintChip(g, sharp.toFloat(), {fill, metal, glass, behind}, tools);
    return image;
}

// A slot of the Pattern Grid, twice as large as on the page.
juce::Image slotWith(const songs::SlotFace& face)
{
    songs::SlotBox box;
    box.show(face);
    return box.createComponentSnapshot(box.getLocalBounds(), true, 2.0f);
}

bool haveSamePixels(const juce::Image& one, const juce::Image& other, juce::Rectangle<int> area)
{
    for (int y = area.getY(); y < area.getBottom(); ++y)
        for (int x = area.getX(); x < area.getRight(); ++x)
            if (one.getPixelAt(x, y) != other.getPixelAt(x, y))
                return false;
    return true;
}

void addAutomation(Pattern& pattern, int notes)
{
    for (int note = 0; note < notes; ++note)
        pattern.automation[{note % tracksInPattern, note / tracksInPattern}] = {};
}
} // namespace

TEST_CASE("through the glass one sees the colours of the notes, and without notes the empty place behind it")
{
    // How much of a colour gets through in the middle, when only it changes from black to white.
    const auto seen = [](const auto& chipOver) {
        const auto redOver = [&](juce::Colour colour) { return chipOver(colour).getPixelAt(37, 24).getFloatRed(); };
        return redOver(juce::Colours::white) - redOver(juce::Colours::black);
    };
    for (const int notes : {1, 4, 16}) {
        CAPTURE(notes);
        const auto alone = glassWith(notes, false), besideNotes = glassWith(notes, true);
        CHECK(seen([&](juce::Colour fill) { return chipWith(besideNotes, {}, fill); }) > 0.6f);
        CHECK(seen([&](juce::Colour behind) { return chipWith(besideNotes, {}, grey, behind); }) == 0);
        CHECK(seen([&](juce::Colour behind) { return chipWith(alone, {}, grey, behind); }) > 0.6f);
        CHECK(seen([&](juce::Colour fill) { return chipWith(alone, {}, fill); }) == 0);
    }
}

TEST_CASE("the glass has no colour of its own")
{
    for (const auto glass : {glassWith(1, false), glassWith(16, false), glassWith(1, true), glassWith(16, true)}) {
        CAPTURE(glass.automationNotes);
        CAPTURE(glass.isAlone);
        const auto chip = chipWith(glass);
        int coloured = 0;
        for (int y = 0; y < sharp.getBottom(); ++y)
            for (int x = 0; x < sharp.getRight(); ++x) {
                const auto colour = chip.getPixelAt(x, y);
                const auto [least, most] = std::minmax({colour.getRed(), colour.getGreen(), colour.getBlue()});
                coloured += colour.getAlpha() > 100 && most - least > 12; // Its light is only a little cool.
            }
        CHECK(coloured == 0);
    }
}

TEST_CASE("a chip of glass has round corners and straight sides")
{
    const auto chip = chipWith(glassWith(16, false));
    const auto opaqueAt = [&](int x, int y) { return chip.getPixelAt(x, y).getFloatAlpha(); };
    for (const int x : {0, sharp.getRight() - 1})
        for (const int y : {0, sharp.getBottom() - 1}) {
            CAPTURE(x);
            CAPTURE(y);
            CHECK(opaqueAt(x, y) < 0.05f);
            CHECK(opaqueAt(37, y) > 0.95f);
            CHECK(opaqueAt(x, 21) > 0.95f);
        }

    // Plain chips have smaller corners. The glass comes in from their shape too.
    const auto inCorner = [](PatternGlass glass) { return chipWith(glass).getPixelAt(1, 2).getFloatAlpha(); };
    REQUIRE(inCorner({}) > 0.2f);
    CHECK(inCorner(glassWith(1, true)) > 0.65f * inCorner({}));
    CHECK(inCorner(glassWith(4, true)) < 0.5f * inCorner({}));
    CHECK(inCorner(glassWith(16, true)) < 0.05f);
}

TEST_CASE("the glass has its light along the upper edge, and more automation makes it brighter without moving anything")
{
    struct Rows {
        std::vector<float> all;
        int brightest = 0, darkest = 0;
    };
    // How bright each row of pixels is, away from the corners.
    const auto rowsOf = [](const juce::Image& chip) {
        Rows rows;
        for (int y = 0; y < sharp.getHeight(); ++y) {
            float sum = 0;
            for (int x = 16; x < 50; ++x)
                sum += brightnessAt(chip, x, y);
            rows.all.push_back(sum / 34);
        }
        rows.brightest = static_cast<int>(std::ranges::max_element(rows.all) - rows.all.begin());
        rows.darkest = static_cast<int>(std::ranges::min_element(rows.all) - rows.all.begin());
        return rows;
    };
    const auto one = rowsOf(chipWith(glassWith(1, false))), some = rowsOf(chipWith(glassWith(4, false))),
               many = rowsOf(chipWith(glassWith(16, false)));
    for (const auto& rows : {one, some, many}) {
        CHECK(rows.brightest == 1);
        CHECK(rows.darkest == 3); // The glass bends the light away there.
    }
    for (const size_t row : {1u, 2u, 8u, 40u}) {
        CAPTURE(row);
        CHECK(one.all[row] < some.all[row]);
        CHECK(some.all[row] < many.all[row]);
    }
    CHECK(many.all[1] > many.all[8] + 0.2f);
    CHECK(rowsOf(chipWith(glassWith(16, true))).brightest == 1);
}

TEST_CASE("the line of light of a plain chip runs out sooner than the rest as the glass comes in")
{
    // How much brighter it is where that line lies than just above and below it.
    const auto lineOn = [](const juce::Image& chip) {
        float sum = 0;
        for (int x = 20; x < 54; ++x)
            sum += brightnessAt(chip, x, 34) - (brightnessAt(chip, x, 30) + brightnessAt(chip, x, 38)) / 2;
        return sum / 34;
    };
    const auto plain = lineOn(chipWith({}));
    CHECK(plain > 0.2f);
    const auto withOne = lineOn(chipWith(glassWith(1, true))), withFour = lineOn(chipWith(glassWith(4, true)));
    CHECK(withOne > 0.55f * plain);
    CHECK(withOne < 0.8f * plain);
    CHECK(withFour < 0.45f * plain);
    CHECK(std::abs(lineOn(chipWith(glassWith(16, false)))) < 0.1f);
}

TEST_CASE("the metal of arp notes shows through the glass, however much automation there is")
{
    const PatternMetal metal{1, 4};
    // The greatest difference that the metal makes in one line.
    const auto metalWith = [&](int automationNotes) {
        const auto glass = glassWith(automationNotes, true);
        const auto without = chipWith(glass), with = chipWith(glass, metal);
        float most = 0;
        for (int x = 4; x < 70; ++x)
            most = std::max(most,
                            std::abs(with.getPixelAt(x, 14).getFloatRed() - without.getPixelAt(x, 14).getFloatRed()));
        return most;
    };
    const auto all = metalWith(0);
    REQUIRE(all > 0.15f);
    for (const int notes : {1, 4, 16}) {
        CAPTURE(notes);
        CHECK(metalWith(notes) > 0.5f * all);
    }
}

TEST_CASE("a chip with automation notes looks the same each time")
{
    for (const auto glass : {glassWith(1, false), glassWith(4, true)})
        CHECK(haveSamePixels(chipWith(glass), chipWith(glass), sharp));
}

TEST_CASE("a finished chip is made once for all that look the same, and again when anything about it changes")
{
    songs::FinishedChips chips{std::make_unique<juce::SoftwareImageType>()};
    int made = 0;
    const auto get = [&](const songs::FinishedChips::Kind& kind) {
        return chips.get(kind, [&](const juce::ImageType& type) {
            ++made;
            return juce::Image{juce::Image::ARGB, 4, 4, true, type};
        });
    };
    const auto gradient = [] { return juce::Image{juce::Image::ARGB, 4, 4, true, juce::SoftwareImageType{}}; };
    const songs::FinishedChips::Kind usual{.gradient = gradient(),
                                           .colour = {},
                                           .metal = {},
                                           .glass = glassWith(1, true),
                                           .behind = juce::Colours::black,
                                           .label = "7A",
                                           .numberToLeft = 0,
                                           .size = {74, 42}};
    const auto first = get(usual);
    CHECK(get(usual) == first);
    CHECK(made == 1);

    std::vector<songs::FinishedChips::Kind> others(8, usual);
    others[0].gradient = gradient();
    others[1].metal.strength = 0.5f;
    others[2].glass = glassWith(2, true);
    others[3].behind = juce::Colours::grey;
    others[4].label = "8A";
    others[5].size.x = 37;
    others[6].numberToLeft = 6.5f;
    others[7].label = "7B";
    for (const auto& other : others)
        CHECK(get(other) != first);
    CHECK(made == 9);
    CHECK(get(usual) == first);
    CHECK(made == 9);

    // Those that nobody has used for long go first.
    for (int number = 100; number < 300; ++number) {
        auto other = usual;
        other.label = songs::patternInRow(number, 0);
        get(other);
        get(usual);
    }
    CHECK(made == 209);
    CHECK(get(usual) == first);
    get(others[0]);
    CHECK(made == 210);
}

TEST_CASE("the number and the frame of a selected chip look the same with automation notes")
{
    songs::SlotFace face{.slot = {0, 0}, .number = 88, .fill = juce::Colour{0xff104030}, .isSelected = true};
    const auto plain = slotWith(face);
    face.glass = glassWith(16, false);
    const auto automated = slotWith(face);
    REQUIRE(plain.getWidth() == 2 * songs::SlotBox::width);
    int whiteInPlain = 0, whiteInBoth = 0;
    for (int y = 8; y < 34; ++y)
        for (int x = 20; x < 58; ++x)
            if (plain.getPixelAt(x, y) == juce::Colours::white) {
                ++whiteInPlain;
                whiteInBoth += automated.getPixelAt(x, y) == juce::Colours::white;
            }
    CHECK(whiteInPlain > 50);
    CHECK(whiteInBoth == whiteInPlain);
    int inFrame = 0, inBoth = 0;
    for (int y = 0; y < plain.getHeight(); ++y)
        for (int x = 0; x < plain.getWidth(); ++x)
            if (plain.getPixelAt(x, y) == look::colour::active) {
                ++inFrame;
                inBoth += automated.getPixelAt(x, y) == look::colour::active;
            }
    CHECK(inFrame > 300);
    CHECK(inBoth == inFrame);
}

TEST_CASE("the glass is darker around the number, also when this moves aside for a sign during a drag")
{
    constexpr float sharpness = 2;
    songs::SlotFace face{.slot = {0, 0}, .number = 88, .fill = look::colour::pattern, .glass = glassWith(16, false)};
    // The same chip without a number, in the same place.
    const auto slot = slotWith(face).getBounds();
    juce::Image bare{juce::Image::ARGB, slot.getWidth(), slot.getHeight(), true, juce::SoftwareImageType{}};
    {
        juce::Graphics g{bare};
        g.addTransform(juce::AffineTransform::scale(sharpness));
        auto tools = songs::ChipTools::with<juce::SoftwareImageType>(songs::digitShapes());
        const auto behind = patterns::behindGlass(look::colour::slotBright, look::colour::pattern);
        songs::paintChip(g, songs::SlotBox::chip(), {face.fill, {}, face.glass, behind}, tools);
    }

    struct Middles {
        double number = 0, shade = 0;
    };
    // From left to right, in pixels. The sign begins at `end`.
    const auto middlesIn = [&](int end) {
        const auto image = slotWith(face);
        // Measure the whole shade, including the parts covered by the strokes of the label.
        auto skin = look::palette()->skin;
        skin.textOnNote = juce::Colours::transparentBlack;
        const test::SkinForATest hiddenText{skin};
        const auto shaded = slotWith(face);
        int white = 0, shadedWhite = 0;
        double whiteAt = 0, dark = 0, darkAt = 0, visibleShade = 0;
        for (int y = 10; y < 34; ++y)
            for (int x = 8; x < end; ++x) {
                const auto visible = brightnessAt(bare, x, y) - brightnessAt(image, x, y);
                if (visible > 0.02f)
                    visibleShade += visible;
                const auto darker = brightnessAt(bare, x, y) - brightnessAt(shaded, x, y);
                if (image.getPixelAt(x, y) == juce::Colours::white) {
                    ++white;
                    shadedWhite += darker > 0.02f;
                    whiteAt += x;
                }
                if (darker > 0.02f) {
                    dark += darker;
                    darkAt += static_cast<double>(darker) * x;
                }
            }
        REQUIRE(white > 50);
        CHECK(shadedWhite == white);
        REQUIRE(visibleShade > 1);
        REQUIRE(dark > 1);
        return Middles{.number = whiteAt / white, .shade = darkAt / dark};
    };
    const auto usual = middlesIn(slot.getWidth() - 8);
    CHECK(usual.shade == doctest::Approx(usual.number).epsilon(0.03));
    for (const auto sign : {songs::DropSign::copy, songs::DropSign::swap}) {
        CAPTURE(static_cast<int>(sign));
        face.sign = sign;
        const auto aside = middlesIn(50);
        CHECK(aside.number < usual.number - 10);
        CHECK(aside.shade == doctest::Approx(aside.number).epsilon(0.05));
    }
}

TEST_CASE("the white number can be read on the glass in every skin, on the page and in the picture of a song")
{
    // The usual colour to the left and right of the number.
    const auto besideNumber = [](const juce::Image& image, juce::Rectangle<int> slot) {
        float red = 0, green = 0, blue = 0;
        for (const float across : {0.25f, 0.27f, 0.75f, 0.77f})
            for (const float down : {0.35f, 0.45f, 0.55f, 0.65f}) {
                const auto place = slot.toFloat().getRelativePoint(across, down).toInt();
                const auto colour = image.getPixelAt(place.x, place.y);
                red += colour.getFloatRed() / 16;
                green += colour.getFloatGreen() / 16;
                blue += colour.getFloatBlue() / 16;
            }
        return juce::Colour::fromFloatRGBA(red, green, blue, 1);
    };
    std::vector<test::ColumnNumbers> columns;
    columns.push_back({0, 1, 2, 3});
    auto song = test::songWithColumns(columns);
    for (auto& pattern : song.patterns) {
        pattern.slots = {};
        addAutomation(pattern, 16);
    }
    const auto layout = songs::songPictureLayout(1, 936, 2.0f);

    const test::SkinForATest usual{{}};
    for (const auto& ready : look::readyMadeSkins()) {
        CAPTURE(ready.name.toStdString());
        look::changeSkin(ready.skin);
        for (const int place : {0, 4}) { // The empty places have two shades.
            const songs::SlotFace face{
                .slot = {place, 0}, .number = 1, .fill = look::colour::pattern, .glass = glassWith(16, false)};
            const auto slot = slotWith(face);
            CHECK(test::contrast(besideNumber(slot, slot.getBounds()), look::colour::textOnNote) > 4);
        }
        const auto picture = songs::songPicture(song, layout, songs::digitShapes(), *look::palette());
        CHECK(test::contrast(besideNumber(picture, layout.slotAt(0, 0)), look::colour::textOnNote) > 4);
    }
}

TEST_CASE("a skin with another colour of automation has the same chips")
{
    const test::SkinForATest usual{{}};
    for (const bool hasNotes : {false, true}) {
        CAPTURE(hasNotes);
        const songs::SlotFace face{
            .slot = {0, 0}, .number = 1, .fill = juce::Colours::teal, .glass = glassWith(16, hasNotes)};
        look::changeSkin({});
        const auto before = slotWith(face);
        look::Skin orange;
        orange.automation = juce::Colour{0xffffb060};
        orange.automationEdge = juce::Colour{0xffb86010};
        look::changeSkin(orange);
        CHECK(haveSamePixels(slotWith(face), before, before.getBounds()));
    }
}

TEST_CASE("a chip in the Pattern Grid changes as soon as its pattern has an automation note, also after Undo")
{
    test::SongRig rig{0, 1};
    const auto isGlass = [&](int place) { return rig.slotInView({place, 0}).glass.isThere(); };
    CHECK_FALSE(isGlass(0));
    REQUIRE(rig.app.editor.apply(setAutomationNote(0, {0, 4}, {.changes = {{"track.1.volume", 90.0}}})));
    rig.deliverChanges();
    CHECK(isGlass(0));
    CHECK_FALSE(isGlass(1));
    rig.undo();
    CHECK_FALSE(isGlass(0));
    rig.redo();
    CHECK(isGlass(0));
    REQUIRE(rig.app.editor.apply(clearAutomation(0, SlotRect::wholeGrid())));
    rig.deliverChanges();
    CHECK_FALSE(isGlass(0));
}

TEST_CASE("the picture of a song shows which patterns have automation, also on small chips")
{
    std::vector<test::ColumnNumbers> columns;
    for (int place = 0; place < 60; ++place)
        columns.push_back({place, 100 + place, 200 + place, 300 + place});
    auto song = test::songWithColumns(columns);
    for (auto& pattern : song.patterns)
        if (shownNumber(pattern.id) >= 300) // The lowest row: automation alone
            pattern.slots = {};
    auto automated = song;
    for (auto& pattern : automated.patterns) {
        const auto number = shownNumber(pattern.id);
        if (number < 100 || number >= 300)
            addAutomation(pattern, 16);
    }
    for (const int side : {936, 156}) {
        CAPTURE(side);
        const auto layout = songs::songPictureLayout(60, side, side > 500 ? 2.0f : 1.0f);
        const auto digits = songs::digitShapes();
        const auto plain = songs::songPicture(song, layout, digits, *look::palette()),
                   changed = songs::songPicture(automated, layout, digits, *look::palette());
        const auto rowsAreAlike = [&](int row) {
            return haveSamePixels(plain, changed, layout.slotAt(0, row).withX(0).withWidth(side));
        };
        CHECK_FALSE(rowsAreAlike(0));
        CHECK(rowsAreAlike(1));
        CHECK(rowsAreAlike(2));
        CHECK_FALSE(rowsAreAlike(3));
    }
}
