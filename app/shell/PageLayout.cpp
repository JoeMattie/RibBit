#include "../files/FilesArea.h"

namespace iconsequence::layout {

namespace {
// From the top of the page to the bottom.
constexpr int topMargin = 5;
constexpr int topHeight = 83;
constexpr int gridHeight = 412;     // 12 rows of 32.5, three lines between them and a 16 high strip for the beats
constexpr int controlsHeight = 104; // Two rows of touch-sized buttons
constexpr int lowerHeight = 177;    // The button grid and the piano, or a large panel
constexpr int bottomMargin = 4;
constexpr int gapBetweenRows = 5;
static_assert(topMargin + topHeight + gridHeight + controlsHeight + lowerHeight + bottomMargin + 3 * gapBetweenRows ==
              pageHeight);

constexpr int filesWidth = 210;
constexpr int buttonsWidth = 344;
constexpr int synthHeight = 48;
constexpr int titleHeight = 58;
constexpr int titleOverControls = 53; // As much as covers the lower row and leaves the upper one free.
constexpr int titleWidth = 1087;
} // namespace

AreaBounds areaBounds()
{
    constexpr int gap = look::size::gap;
    auto page = juce::Rectangle<int>{pageWidth, pageHeight}.reduced(gap, 0);
    page.removeFromTop(topMargin);
    page.removeFromBottom(bottomMargin);
    const auto takeRow = [&page](int height) {
        const auto row = page.removeFromTop(height);
        page.removeFromTop(gapBetweenRows);
        return row;
    };

    AreaBounds areas;
    areas.songs = takeRow(topHeight);
    areas.files = areas.songs.removeFromLeft(filesWidth);
    areas.songs.removeFromLeft(gapBetweenRows);
    areas.logo = FilesArea::logoPlace(areas.files.withZeroOrigin()) + areas.files.getPosition();
    areas.soundWarning = FilesArea::titlePlace(areas.files.withZeroOrigin()) + areas.files.getPosition();

    areas.window = page;
    areas.windowTitle = page.withHeight(titleHeight);
    areas.grid = takeRow(gridHeight);
    areas.controls = takeRow(controlsHeight);
    areas.largePanel = page;
    areas.panelTitle = {page.getX(), areas.controls.getBottom() - titleOverControls, titleWidth, titleHeight};

    areas.buttons = page.removeFromLeft(buttonsWidth);
    page.removeFromLeft(gap);
    areas.synth = takeRow(synthHeight);
    areas.keyboard = page;
    return areas;
}

} // namespace iconsequence::layout
