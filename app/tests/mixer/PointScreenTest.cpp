// The small screen of the pumper on the pixels of the monitor: its points touch each other, and of the very fine lines
// between them there are all or none.

#include "../controls/Rig.h"
#include "mixer/EffectCard.h"
#include "mixer/MixerButton.h"
#include "mixer/pedals/PointScreen.h"

#include <cmath>

using namespace iconsequence;
using mixer::PointScreen;

namespace {
const juce::Rectangle<float> areaOfPoints{126.9f, 29.8f, 196.2f, 46.22f}; // On the pedal.
constexpr float lightOfLine = 0.24f * 0.25f; // What one takes away, for each pixel of the monitor in a unit.

// JUCE itself draws into it, so it is the same on every system. Windows gives a line only whole eighths of a pixel.
juce::Image blackPicture(int width, int height)
{
    return {juce::Image::RGB, width, height, true, juce::SoftwareImageType{}};
}

// How much darker each column of pixels is than the brightest one, and each row. Of each, the brightest pixel counts.
struct Darkness {
    void add(const juce::Image& picture)
    {
        brightestOfColumns.resize(static_cast<size_t>(picture.getWidth()));
        brightestOfRows.resize(static_cast<size_t>(picture.getHeight()));
        for (int y = 0; y < picture.getHeight(); ++y)
            for (int x = 0; x < picture.getWidth(); ++x) {
                const auto brightness = picture.getPixelAt(x, y).getBrightness();
                auto& ofColumn = brightestOfColumns[static_cast<size_t>(x)];
                auto& ofRow = brightestOfRows[static_cast<size_t>(y)];
                ofColumn = std::max(ofColumn, brightness);
                ofRow = std::max(ofRow, brightness);
            }
    }

    // All that is missing in the pixels around this place.
    static float around(float place, const std::vector<float>& brightest)
    {
        const auto most = *std::ranges::max_element(brightest);
        const int middle = static_cast<int>(std::floor(place)), last = static_cast<int>(brightest.size()) - 1;
        float missing = 0;
        for (int each = std::max(0, middle - 1); each <= std::min(middle + 1, last); ++each)
            missing += 1 - brightest[static_cast<size_t>(each)] / most;
        return missing;
    }

    std::vector<float> brightestOfColumns, brightestOfRows;
};
} // namespace

TEST_CASE("at each size of the window, all lines between the points of the pumper are there, or none")
{
    test::Rig rig;
    PageView page{rig.model};
    REQUIRE(rig.app.workspace.change(setEffect(0, Pumper{})));
    test::find<MixerButton>(page, "Mixer").onClick();
    test::click(page, "FX Shelf");
    rig.deliverChanges();
    auto& card = test::find<mixer::EffectCard>(page, "FX 1");

    struct Size {
        juce::Point<int> window;
        float pixels; // Of the monitor, for each one of the window.
    };
    for (const auto& [window, pixels] : {Size{{1280, 800}, 1}, {{1280, 800}, 1.25f}, {{1280, 800}, 1.48f},
                                         {{1280, 800}, 1.5f}, {{1280, 800}, 1.52f}, {{1280, 800}, 2}, {{960, 600}, 1},
                                         {{960, 600}, 1.25f}, {{960, 600}, 1.5f}, {{960, 600}, 2}}) {
        CAPTURE(window.toString());
        CAPTURE(pixels);
        page.setSize(window.x, window.y);
        // Without the outermost points, which have no line beside them. Many are never bright in the highest rows.
        const auto points = page.getLocalArea(&card, areaOfPoints) * pixels;
        const auto width = points.getWidth() / PointScreen::columns, height = points.getHeight() / PointScreen::rows;
        const auto seen = points.withTrimmedTop(3 * height).reduced(width / 2, height / 2).toNearestInt();
        Darkness darkness;
        card.showView(mixer::ViewOfPumper::frogs);
        for (int picture = 0; picture < 64; picture += 4) {
            card.danceTo(picture);
            // As a window draws it. createComponentSnapshot would squeeze the page a little to fit onto whole pixels.
            auto image = blackPicture(seen.getWidth(), seen.getHeight());
            {
                juce::Graphics g{image};
                g.addTransform(juce::AffineTransform::scale(pixels).translated(-seen.getPosition().toFloat()));
                page.paintEntireComponent(g, true);
            }
            darkness.add(image);
        }

        const float perUnit = pixels * static_cast<float>(window.x) / 1280;
        const float expected = perUnit < 1.499f ? 0 : lightOfLine * perUnit;
        constexpr float rounding = 0.02f;
        for (int column = 1; column < PointScreen::columns; ++column) {
            CAPTURE(column);
            const auto place = points.getX() + static_cast<float>(column) * width - static_cast<float>(seen.getX());
            CHECK(std::abs(Darkness::around(place, darkness.brightestOfColumns) - expected) < rounding);
        }
        for (int row = 5; row < PointScreen::rows; ++row) {
            CAPTURE(row);
            const auto place = points.getY() + static_cast<float>(row) * height - static_cast<float>(seen.getY());
            CHECK(std::abs(Darkness::around(place, darkness.brightestOfRows) - expected) < rounding);
        }
    }
}

TEST_CASE("wherever a screen of points begins inside a pixel, all of its lines are there, or none")
{
    juce::MemoryOutputStream png;
    const juce::Image twoPictures{juce::Image::RGB, PointScreen::columns, 2 * PointScreen::rows, true};
    REQUIRE(juce::PNGImageFormat{}.writeImageToStream(twoPictures, png));
    const PointScreen screen{{static_cast<const char*>(png.getData()), static_cast<int>(png.getDataSize())},
                             areaOfPoints};
    CHECK(screen.count() == 2);
    for (const float perUnit : {0.75f, 1.0f, 1.49f, 1.5f, 1.51f, 1.875f, 2.0f, 3.0f})
        for (const auto& origin : {juce::Point<float>{}, {0.25f, 0.5f}, {17.37f, 3.81f}}) {
            CAPTURE(perUnit);
            CAPTURE(origin.toString());
            const auto points = areaOfPoints * perUnit + origin;
            const auto seen = points.getLargestIntegerWithin(); // At the edge, the lines end inside a pixel.
            auto image = blackPicture(seen.getRight(), seen.getBottom());
            {
                juce::Graphics g{image};
                g.fillAll(juce::Colours::white);
                g.addTransform(juce::AffineTransform::scale(perUnit).translated(origin));
                screen.drawLines(g, {perUnit, origin});
            }
            Darkness darkness;
            darkness.add(image.getClippedImage(seen));
            const auto first = points.getPosition() - seen.getPosition().toFloat();
            const juce::Point point{points.getWidth() / PointScreen::columns, points.getHeight() / PointScreen::rows};
            const float expected = perUnit < 1.499f ? 0 : lightOfLine * perUnit;
            const auto isExpected = [expected](float missing) { return std::abs(missing - expected) < 0.015f; };
            for (int column = 1; column < PointScreen::columns; ++column)
                CHECK(isExpected(
                    Darkness::around(first.x + static_cast<float>(column) * point.x, darkness.brightestOfColumns)));
            for (int row = 1; row < PointScreen::rows; ++row)
                CHECK(isExpected(
                    Darkness::around(first.y + static_cast<float>(row) * point.y, darkness.brightestOfRows)));
        }
}

TEST_CASE("a screen of points shows exactly the same picture after a move by whole pixels")
{
    juce::Image points{juce::Image::RGB, PointScreen::columns, PointScreen::rows, true};
    juce::Random dice{62};
    for (int y = 0; y < points.getHeight(); ++y)
        for (int x = 0; x < points.getWidth(); ++x)
            points.setPixelAt(x, y, juce::Colour::greyLevel(static_cast<float>(dice.nextInt(4)) / 3.0f));
    juce::MemoryOutputStream png;
    REQUIRE(juce::PNGImageFormat{}.writeImageToStream(points, png));
    const PointScreen screen{{static_cast<const char*>(png.getData()), static_cast<int>(png.getDataSize())},
                             areaOfPoints};
    for (const float perUnit : {1.0f, 1.5f, 2.0f}) {
        CAPTURE(perUnit);
        const auto drawnAt = [&](juce::Point<float> origin) {
            const auto size = (areaOfPoints.getBottomRight() * perUnit).roundToInt() + juce::Point{2, 2};
            juce::Image image{juce::Image::ARGB, size.x, size.y, true};
            juce::Graphics g{image};
            g.addTransform(juce::AffineTransform::scale(perUnit));
            screen.drawPoints(g, screen.picture(0), juce::Colours::white, {perUnit, origin});
            return image;
        };
        const auto countOther = [](const juce::Image& one, const juce::Image& other) {
            int count = 0;
            for (int y = 0; y < one.getHeight(); ++y)
                for (int x = 0; x < one.getWidth(); ++x)
                    count += one.getPixelAt(x, y) != other.getPixelAt(x, y) ? 1 : 0;
            return count;
        };
        const auto atCorner = drawnAt({});
        CHECK(countOther(atCorner, drawnAt({104, 0})) == 0);
        CHECK(countOther(atCorner, drawnAt({1717, 640})) == 0);
    }
}
