#include "../files/FilesArea.h"
#include "../grid/GridLayout.h"
#include "../songs/ColumnBox.h"

namespace iconsequence::layout {

namespace {
// From the top of the page to the bottom.
constexpr int topMargin = 5;
constexpr int topHeight = songs::ColumnBox::height + 2; // All rows of the song, and the edge of their panel
constexpr int gridHeight = grid::GridLayout::wholeHeight;
constexpr int controlsHeight = 104; // Two rows of touch-sized buttons
constexpr int lowerHeight = 177;    // The synth strip and the piano, or a large panel
constexpr int bottomMargin = 4;
constexpr int gapBetweenRows = 5;
static_assert(topMargin + topHeight + gridHeight + controlsHeight + lowerHeight + bottomMargin + 3 * gapBetweenRows ==
              pageHeight);
static_assert(grid::GridLayout::wholeWidth + 2 * look::size::gap == pageWidth);

constexpr int filesWidth = 202;
constexpr int shelfWidth = 344;
constexpr int synthHeight = 48;
constexpr int titleHeight = 58;
constexpr int titleOverControls = 53; // As much as covers the lower row and leaves the upper one free.
constexpr int titleWidth = 1159;
constexpr int rowWidth = 815; // Up to Slower.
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
    areas.transport = areas.songs.removeFromRight(346);
    areas.songs.removeFromRight(gapBetweenRows);
    areas.logo = FilesArea::logoPlace(areas.files.withZeroOrigin()) + areas.files.getPosition();
    areas.soundWarning = FilesArea::titlePlace(areas.files.withZeroOrigin()) + areas.files.getPosition();
    areas.message = FilesArea::placeAboveButtons(areas.files.withZeroOrigin()) + areas.files.getPosition();

    areas.window = page;
    areas.windowTitle = page.withHeight(titleHeight);
    areas.grid = takeRow(gridHeight);
    areas.shelf = page.removeFromLeft(shelfWidth);
    page.removeFromLeft(gap);
    areas.controls = takeRow(controlsHeight);
    areas.largePanel = page.withLeft(areas.shelf.getX());
    areas.panelTitle = {areas.shelf.getX(), areas.controls.getBottom() - titleOverControls, titleWidth, titleHeight};
    areas.panelRow = areas.panelTitle.withWidth(rowWidth);
    areas.synth = takeRow(synthHeight);
    areas.keyboard = page;
    return areas;
}

} // namespace iconsequence::layout
