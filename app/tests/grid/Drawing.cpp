#include "Drawing.h"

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
} // namespace

juce::Image drawGrid(const grid::GridPicture& picture, float scale)
{
    const auto size = (gridArea().toFloat() * scale).getSmallestIntegerContainer();
    juce::Image image{juce::Image::RGB, size.getWidth(), size.getHeight(), true};
    juce::Graphics g{image};
    drawInto(g, picture, scale);
    return image;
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
    int largest = 0;
    for (int y = 0; y < a.getHeight(); ++y)
        for (int x = 0; x < a.getWidth(); ++x) {
            const auto first = a.getPixelAt(x, y), second = b.getPixelAt(x, y);
            largest = std::max({largest, std::abs(first.getRed() - second.getRed()),
                                std::abs(first.getGreen() - second.getGreen()),
                                std::abs(first.getBlue() - second.getBlue())});
        }
    return largest;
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
