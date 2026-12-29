#include "PointScreen.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace iconsequence::mixer {

namespace {
juce::Rectangle<float> pointIn(juce::Rectangle<float> area, int columns, int rows, int column, int row)
{
    const auto width = area.getWidth() / static_cast<float>(columns),
               height = area.getHeight() / static_cast<float>(rows);
    return {area.getX() + static_cast<float>(column) * width, area.getY() + static_cast<float>(row) * height, width,
            height};
}
} // namespace

void drawTouchingPoints(juce::Graphics& g, juce::Rectangle<float> area, int columns, const std::vector<float>& lights,
                        juce::Colour colour, const grid::Pixels& pixels)
{
    // Whole pixels from the corner of the window make no difference to the picture. They would only change the last
    // digits of the sums, and with them a few pixels wherever else the pedal stands.
    const juce::Point origin{pixels.origin.x - std::floor(pixels.origin.x),
                             pixels.origin.y - std::floor(pixels.origin.y)};
    const auto inPixels = [&](juce::Rectangle<float> part) { return part * pixels.perUnit + origin; };
    const auto all = inPixels(area).getSmallestIntegerContainer();
    std::vector<float> light(static_cast<size_t>(all.getWidth() * all.getHeight()));

    const int rows = static_cast<int>(lights.size()) / columns;
    for (int row = 0; row < rows; ++row)
        for (int column = 0; column < columns; ++column) {
            const auto point = inPixels(pointIn(area, columns, rows, column, row));
            const auto touched = point.getSmallestIntegerContainer().getIntersection(all);
            for (int y = touched.getY(); y < touched.getBottom(); ++y)
                for (int x = touched.getX(); x < touched.getRight(); ++x) {
                    const auto covered = juce::Rectangle{x, y, 1, 1}.toFloat().getIntersection(point);
                    light[static_cast<size_t>((y - all.getY()) * all.getWidth() + x - all.getX())] +=
                        lights[static_cast<size_t>(row * columns + column)] * covered.getWidth() * covered.getHeight();
                }
        }

    juce::Image image{juce::Image::ARGB, all.getWidth(), all.getHeight(), true, juce::SoftwareImageType{}};
    {
        juce::Image::BitmapData shown{image, juce::Image::BitmapData::writeOnly};
        auto next = light.begin();
        for (int y = 0; y < all.getHeight(); ++y)
            for (int x = 0; x < all.getWidth(); ++x)
                shown.setPixelColour(x, y, colour.withAlpha(std::min(1.0f, *next++)));
    }
    g.setOpacity(1);
    g.drawImageTransformed(image, juce::AffineTransform::translation(all.getPosition().toFloat() - origin)
                                      .scaled(1 / pixels.perUnit));
}

// A small picture gets soft when it is drawn much larger. That takes the most time, so both go into one.
void drawGlowOf(juce::Graphics& g, juce::Rectangle<int> area,
                const std::function<void(juce::Graphics&, const grid::Pixels&)>& draw)
{
    constexpr int unitsPerPixel = 2;
    juce::Image tight{juce::Image::ARGB, area.getWidth() / unitsPerPixel, area.getHeight() / unitsPerPixel, true,
                      juce::SoftwareImageType{}};
    {
        juce::Graphics onSmall{tight};
        const auto corner = -area.getPosition().toFloat();
        constexpr float perUnit = 1.0f / unitsPerPixel;
        onSmall.addTransform(juce::AffineTransform::translation(corner).scaled(perUnit));
        draw(onSmall, {perUnit, corner * perUnit});
    }
    juce::Image both{juce::Image::ARGB, tight.getWidth(), tight.getHeight(), true, juce::SoftwareImageType{}};
    {
        juce::Graphics onSmall{both};
        for (const auto& [glow, strength] : {std::pair{tight, 0.2f}, {halfOf(halfOf(tight)), 0.1f}}) {
            onSmall.setOpacity(strength);
            onSmall.drawImage(glow, both.getBounds().toFloat());
        }
    }
    const juce::Graphics::ScopedSaveState asBefore{g};
    g.setOpacity(1);
    g.drawImage(both, area.toFloat());
}

PointScreen::PointScreen(PedalPicture::File png, juce::Rectangle<float> areaOfPoints) : area(areaOfPoints)
{
    const auto image = juce::ImageFileFormat::loadFrom(png.data, static_cast<size_t>(png.size));
    jassert(image.getWidth() == columns && image.getHeight() % rows == 0);
    const juce::Image::BitmapData pixels{image, juce::Image::BitmapData::readOnly};
    pictures.resize(static_cast<size_t>(image.getHeight() / rows));
    for (int y = 0; y < image.getHeight(); ++y)
        for (int x = 0; x < columns; ++x)
            pictures[static_cast<size_t>(y / rows)][static_cast<size_t>(y % rows * columns + x)] =
                pixels.getPixelColour(x, y).getRed() / 85;
}

juce::Rectangle<float> PointScreen::pointAt(int column, int row) const
{
    return pointIn(area, columns, rows, column, row);
}

void PointScreen::drawPoints(juce::Graphics& g, const Points& points, juce::Colour colour,
                             const grid::Pixels& pixels) const
{
    constexpr std::array strengths{0.04f, 0.32f, 0.63f, 1.0f};
    std::vector<float> lights(points.size());
    std::ranges::transform(points, lights.begin(), [&](int step) { return strengths[static_cast<size_t>(step)]; });
    drawTouchingPoints(g, area, columns, lights, colour, pixels);
}

void PointScreen::drawLines(juce::Graphics& g, const grid::Pixels& pixels) const
{
    constexpr float leastPixelsPerUnit = 1.5f, rounding = 0.001f, width = 0.25f, darkness = 0.24f;
    if (pixels.perUnit < leastPixelsPerUnit - rounding)
        return;
    g.setColour(juce::Colours::black.withAlpha(darkness));
    for (int column = 1; column < columns; ++column)
        g.fillRect(pointAt(column, 0).getX() - width / 2, area.getY(), width, area.getHeight());
    for (int row = 1; row < rows; ++row)
        g.fillRect(area.getX(), pointAt(0, row).getY() - width / 2, area.getWidth(), width);
}

} // namespace iconsequence::mixer
