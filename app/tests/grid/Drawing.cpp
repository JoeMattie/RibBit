#include "Drawing.h"
#include "ExamplePatterns.h"

#include <doctest/doctest.h>

#include <algorithm>

namespace iconsequence::test {

namespace {
juce::Rectangle<int> gridArea()
{
    return layout::areaBounds().grid.withZeroOrigin();
}

void drawInto(juce::Graphics& g, const grid::GridPicture& picture, float scale)
{
    g.fillAll(look::colour::page);
    g.addTransform(juce::AffineTransform::scale(scale));
    look::drawPanel(g, gridArea());
    paintGrid(g, grid::GridLayout{gridArea()}, picture, {.perUnit = scale, .origin = {}});
}

int largestDifference(juce::Colour one, juce::Colour other)
{
    return std::max({std::abs(one.getRed() - other.getRed()), std::abs(one.getGreen() - other.getGreen()),
                     std::abs(one.getBlue() - other.getBlue())});
}
} // namespace

juce::Image drawGrid(const grid::GridPicture& picture, float scale)
{
    const auto size = (gridArea().toFloat() * scale).getSmallestIntegerContainer();
    juce::Image image{juce::Image::RGB, size.getWidth(), size.getHeight(), true};
    juce::Graphics g{image};
    drawInto(g, picture, scale);
    return image;
}

grid::GridPicture withTails(grid::GridPicture picture)
{
    picture.tails = grid::TailsOnScreen{}.of(picture.slots, std::make_shared<const Song>(songWithEverySound()));
    return picture;
}

void redrawChanges(juce::Image& image, const grid::GridPicture& before, const grid::GridPicture& after, float scale)
{
    juce::RectangleList<int> changedPixels;
    for (const auto& area : changedAreas(grid::GridLayout{gridArea()}, before, after))
        changedPixels.add((area.toFloat() * scale).getSmallestIntegerContainer());
    redraw(image, after, changedPixels, scale);
}

void redraw(juce::Image& image, const grid::GridPicture& picture, const juce::RectangleList<int>& pixels, float scale)
{
    juce::Graphics g{image};
    if (g.reduceClipRegion(pixels))
        drawInto(g, picture, scale);
}

int largestDifference(const juce::Image& a, const juce::Image& b)
{
    REQUIRE(a.getBounds() == b.getBounds());
    const juce::Image::BitmapData pixelsOfA{a, juce::Image::BitmapData::readOnly},
        pixelsOfB{b, juce::Image::BitmapData::readOnly};
    int largest = 0;
    for (int y = 0; y < a.getHeight(); ++y)
        for (int x = 0; x < a.getWidth(); ++x) {
            const auto first = pixelsOfA.getPixelColour(x, y), second = pixelsOfB.getPixelColour(x, y);
            if (first != second)
                largest = std::max(largest, largestDifference(first, second));
        }
    return largest;
}

juce::Image atHalfStrength(const juce::Image& image)
{
    auto half = image.createCopy();
    const juce::Image::BitmapData pixels{half, juce::Image::BitmapData::readWrite};
    for (int y = 0; y < half.getHeight(); ++y)
        for (int x = 0; x < half.getWidth(); ++x)
            pixels.setPixelColour(x, y, pixels.getPixelColour(x, y).interpolatedWith(look::colour::panel, 0.5f));
    return half;
}

bool isTinted(juce::Colour before, juce::Colour after, juce::Colour tint)
{
    constexpr int fromRounding = 2;
    for (float share = 0.1f; share < 1.0f; share += 0.01f)
        if (largestDifference(after, before.interpolatedWith(tint, share)) <= fromRounding)
            return true;
    return false;
}

juce::Image stacked(const std::vector<juce::Image>& images)
{
    constexpr int gap = 12;
    const auto bounds = images.front().getBounds();
    const auto rowHeight = bounds.getHeight() + gap;
    juce::Image all{juce::Image::RGB, bounds.getWidth(), rowHeight * static_cast<int>(images.size()) - gap, true};
    juce::Graphics g{all};
    g.fillAll(juce::Colours::white);
    for (int row = 0; const auto& image : images)
        g.drawImageAt(image, 0, rowHeight * row++);
    return all;
}

void keepToLookAt(const juce::Image& image, const juce::String& name)
{
    const auto folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    if (folder.isEmpty())
        return;
    const auto file = juce::File{folder}.getChildFile(name + ".png");
    file.deleteFile();
    juce::FileOutputStream stream{file};
    REQUIRE(stream.openedOk());
    REQUIRE(juce::PNGImageFormat{}.writeImageToStream(image, stream));
}

} // namespace iconsequence::test
