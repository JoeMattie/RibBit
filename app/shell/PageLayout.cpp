#include "../files/FilesArea.h"
#include "../grid/GridLayout.h"
#include "../songs/ColumnBox.h"

namespace iconsequence::layout {

namespace {
// From the top of the page to the bottom.
constexpr int topMargin = 5;
constexpr int topHeight = songs::ColumnBox::height + 2; // All rows of the song, and the edge of their panel
constexpr int gridHeight = grid::GridLayout::wholeHeight;
constexpr int controlsHeight = 51;
constexpr int synthHeight = 48;
constexpr int lowerHeight = 177; // Keyboard or a large panel
constexpr int bottomMargin = 4;
constexpr int gapBetweenRows = 5;
static_assert(topMargin + topHeight + controlsHeight + gridHeight + synthHeight + lowerHeight + bottomMargin +
                  4 * gapBetweenRows == pageHeight);
static_assert(grid::GridLayout::wholeWidth + 2 * look::size::gap == pageWidth);

constexpr int filesWidth = 202;
constexpr int shelfWidth = 272;
constexpr int titleHeight = 58;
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
    areas.transport = areas.songs.removeFromRight(393);
    areas.songs.removeFromRight(gapBetweenRows);
    areas.logo = FilesArea::logoPlace(areas.files.withZeroOrigin()) + areas.files.getPosition();
    areas.soundWarning = FilesArea::titlePlace(areas.files.withZeroOrigin()) + areas.files.getPosition();
    areas.message = FilesArea::messagePlace(areas.files.withZeroOrigin()) + areas.files.getPosition();

    areas.window = page;
    areas.windowTitle = page.withHeight(titleHeight);
    areas.controls = takeRow(controlsHeight);
    const int viewsLeft = page.getRight() - gap - viewWidth;
    constexpr int viewHeight = synthHeight + gapBetweenRows;
    const int writeLeft = viewsLeft - 6 - writeWidth;
    areas.writeView = {writeLeft, areas.controls.getY(), writeWidth, viewHeight};
    areas.gridViews = {viewsLeft, areas.controls.getY(), viewWidth, viewHeight};
    areas.controls.setRight(writeLeft - 6);
    areas.grid = takeRow(gridHeight);
    areas.footerViews = {viewsLeft, page.getY() - 1, viewWidth, viewHeight};
    areas.shelf = page.removeFromLeft(shelfWidth);
    page.removeFromLeft(gap);
    areas.synth = takeRow(synthHeight);
    areas.keyboard = page;
    areas.largePanel = page.withLeft(areas.shelf.getX());
    areas.panelTitle = {areas.shelf.getX(), areas.largePanel.getY() - titleHeight,
                        viewsLeft - areas.shelf.getX(), titleHeight};
    areas.panelRow = areas.panelTitle;
    return areas;
}

} // namespace iconsequence::layout
