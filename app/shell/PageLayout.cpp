#include "../sound/OverloadLine.h"

namespace iconsequence::layout {

namespace {
constexpr int topHeight = 88;
constexpr int gridHeight = 328;     // 8 rows of 39 and a 16 high strip for beats and the playhead
constexpr int controlsHeight = 104; // Two rows of touch-sized buttons
constexpr int synthHeight = 56;
constexpr int keyboardHeight = 140;
constexpr int filesWidth = 280;
constexpr int optionsWidth = 344; // Two columns of five touch-sized toggles
constexpr int overloadTop = 5;
} // namespace

AreaBounds areaBounds()
{
    constexpr int gap = look::size::gap;
    auto page = juce::Rectangle<int>{pageWidth, pageHeight}.reduced(gap);
    const auto takeRow = [&page](int height) {
        const auto row = page.removeFromTop(height);
        page.removeFromTop(gap);
        return row;
    };

    AreaBounds areas;
    areas.songs = takeRow(topHeight);
    areas.files = areas.songs.removeFromLeft(filesWidth);
    areas.songs.removeFromLeft(gap);

    areas.window = page;
    areas.grid = takeRow(gridHeight);
    areas.controls = takeRow(controlsHeight);
    areas.largePanel = page;

    areas.options = page.removeFromLeft(optionsWidth);
    areas.overload = areas.options.withHeight(OverloadLine::height).reduced(gap, 0).translated(0, overloadTop);
    page.removeFromLeft(gap);

    areas.synth = takeRow(synthHeight);
    areas.keyboard = takeRow(keyboardHeight);
    areas.soundBar = page;
    return areas;
}

} // namespace iconsequence::layout
