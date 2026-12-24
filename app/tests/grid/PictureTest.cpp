#include "ExamplePatterns.h"
#include "app.h"
#include "grid/GridPicture.h"

#include <doctest/doctest.h>

using namespace iconsequence;
using grid::GridPicture;

namespace {
// Set ICONSEQUENCE_PICTURES to a folder to look at what these tests draw.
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

juce::Image draw(const GridPicture& picture, float scale = 1.0f)
{
    const auto area = layout::areaBounds().grid.withZeroOrigin();
    juce::Image image{juce::Image::RGB, juce::roundToInt(static_cast<float>(area.getWidth()) * scale),
                      juce::roundToInt(static_cast<float>(area.getHeight()) * scale), true};
    juce::Graphics g{image};
    g.addTransform(juce::AffineTransform::scale(scale));
    look::drawPanel(g, area);
    paintGrid(g, grid::GridLayout{area}, picture);
    return image;
}
} // namespace

TEST_CASE("pictures to check by eye")
{
    GridPicture picture{.pattern = test::busyPattern(),
                        .cursor = {2, 5},
                        .selection = {.track = 2, .step = 5, .tracks = 3, .steps = 6},
                        .playheadStep = 12,
                        .playheadStyle = PlayheadStyle::box,
                        .liftedFrom = std::nullopt};
    keepToLookAt(draw(picture, 2.0f), "busy-box");
    keepToLookAt(draw(picture, 1.0f), "busy-box-100");
    keepToLookAt(draw(picture, 0.6f), "busy-box-smallest");
    picture.playheadStyle = PlayheadStyle::lineBehindNotes;
    keepToLookAt(draw(picture, 2.0f), "busy-line-behind");
    picture.playheadStyle = PlayheadStyle::lineInFrontOfNotes;
    keepToLookAt(draw(picture, 2.0f), "busy-line-in-front");
    picture.playheadStyle = PlayheadStyle::dash;
    keepToLookAt(draw(picture, 2.0f), "busy-dash");
    keepToLookAt(draw(GridPicture{.pattern = {}, .cursor = {}, .selection = {}, .playheadStep = 0}, 2.0f), "empty");
}
