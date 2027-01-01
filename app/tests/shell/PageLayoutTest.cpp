#include "app.h"
#include "shell/RefusedClicks.h"
#include "sound/OverloadLine.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <vector>

using namespace iconsequence;

namespace {
std::vector<juce::Rectangle<int>> everyArea()
{
    const auto a = layout::areaBounds();
    return {a.files, a.songs, a.transport, a.grid, a.shelf, a.controls, a.synth, a.keyboard};
}

// Everything on the page that draws or can be pressed and holds nothing else.
void addInnermost(std::vector<juce::Component*>& found, juce::Component& parent)
{
    for (auto* child : parent.getChildren()) {
        if (dynamic_cast<RefusedClicks*>(child) != nullptr)
            continue; // Lies behind the page and does nothing.
        if (child->getNumChildComponents() > 0)
            addInnermost(found, *child);
        else
            found.push_back(child);
    }
}
} // namespace

TEST_CASE("areas fill the page without touching each other or the edge")
{
    const juce::Rectangle<int> page{layout::pageWidth, layout::pageHeight};
    const auto areas = everyArea();
    constexpr int smallestGap = 4;

    for (size_t i = 0; i < areas.size(); ++i) {
        CHECK(page.reduced(look::size::gap, smallestGap).contains(areas[i]));
        for (size_t j = i + 1; j < areas.size(); ++j)
            CHECK_FALSE(areas[i].expanded(smallestGap / 2).intersects(areas[j].expanded(smallestGap / 2)));
    }
}

TEST_CASE("the bank stands left of the instrument strip and keys with the view area on the right")
{
    const auto a = layout::areaBounds();
    CHECK(a.shelf.getX() == a.grid.getX());
    CHECK(a.shelf.getY() == a.synth.getY());
    CHECK(a.shelf.getBottom() == a.keyboard.getBottom());
    CHECK(a.gridViews.getX() == a.footerViews.getX());
    CHECK(a.gridViews.getY() == a.controls.getY());
    CHECK(a.writeView.getY() == a.controls.getY());
    CHECK(a.writeView.getHeight() == a.gridViews.getHeight());
    CHECK(a.controls.getRight() < a.writeView.getX());
    CHECK(a.writeView.getRight() < a.gridViews.getX());
    CHECK(a.gridViews.getBottom() <= a.grid.getY());
    CHECK(a.footerViews.getY() >= a.grid.getBottom());
    CHECK(a.footerViews.getBottom() <= a.keyboard.getY());
    CHECK(a.controls.getBottom() < a.synth.getY());
    for (const auto& area : {a.synth, a.keyboard}) {
        CHECK(area.getX() == a.shelf.getRight() + look::size::gap);
        CHECK(area.getRight() == a.grid.getRight());
    }
}

TEST_CASE("no two buttons on the page lie on each other")
{
    AppModel model{std::make_unique<juce::PropertySet>()};
    PageView page{model};
    std::vector<juce::Component*> parts;
    addInnermost(parts, page);
    std::erase_if(parts, [](auto* part) { return dynamic_cast<juce::Button*>(part) == nullptr || !part->isVisible(); });
    CHECK(parts.size() > 40);
    const auto placeOf = [&](juce::Component& part) { return page.getLocalArea(&part, part.getLocalBounds()); };
    for (std::size_t i = 0; i < parts.size(); ++i)
        for (std::size_t j = i + 1; j < parts.size(); ++j) {
            CAPTURE(parts[i]->getTitle());
            CAPTURE(parts[j]->getTitle());
            const auto overlap = placeOf(*parts[i]).getIntersection(placeOf(*parts[j]));
            for (int y = overlap.getY(); y < overlap.getBottom(); ++y)
                for (int x = overlap.getX(); x < overlap.getRight(); ++x) {
                    const auto hits = [&](juce::Component* part) {
                        const auto point = part->getLocalPoint(&page, juce::Point{x, y});
                        return part->hitTest(point.x, point.y);
                    };
                    REQUIRE_FALSE((hits(parts[i]) && hits(parts[j])));
                }
        }
}

// app/README.md promises these sizes to the people who build the areas.
TEST_CASE("areas have the sizes their builders were promised")
{
    const auto a = layout::areaBounds();
    CHECK(a.grid.getWidth() == 1264);
    CHECK(a.grid.getHeight() == 389);
    CHECK(a.controls.getWidth() == 1020);
    CHECK(a.controls.getHeight() == 51);
    CHECK(a.writeView.getWidth() == layout::writeWidth);
    CHECK(a.keyboard.getWidth() == 984);
    CHECK(a.keyboard.getHeight() == 177);
    CHECK(a.synth.getWidth() == 984);
    CHECK(a.synth.getHeight() == 48);
    CHECK(a.shelf.getWidth() == 272);
    CHECK(a.shelf.getHeight() == 230);
    CHECK(a.songs.getWidth() == 659);
    CHECK(a.transport.getWidth() == 393);
    CHECK(a.songs.getHeight() == 106);
    CHECK(a.files.getWidth() == 202);
    CHECK(a.files.getHeight() == 106);
}

TEST_CASE("the shared controls have the same gap to both grids")
{
    const auto a = layout::areaBounds();
    CHECK(a.controls.getY() - a.songs.getBottom() == 5);
    CHECK(a.grid.getY() - a.controls.getBottom() == 5);
    CHECK(a.synth.getY() - a.grid.getBottom() == 5);
}

TEST_CASE("a window covers everything below the top row")
{
    const auto a = layout::areaBounds();
    CHECK(a.window.getWidth() == 1264);
    CHECK(a.window.getHeight() == 680);
    CHECK_FALSE(a.window.intersects(a.files));
    CHECK_FALSE(a.window.intersects(a.songs));
    for (const auto& area :
         {a.grid, a.shelf, a.controls, a.writeView, a.synth, a.keyboard, a.largePanel, a.panelTitle, a.windowTitle})
        CHECK(a.window.contains(area));
}

TEST_CASE("the title of a large panel lies right above it, over the lower row of the controls")
{
    const auto a = layout::areaBounds();
    CHECK_FALSE(a.panelTitle.intersects(a.grid));
    CHECK(a.panelTitle.getBottom() == a.largePanel.getY());
    CHECK(a.panelTitle.getX() == a.largePanel.getX());
    CHECK(a.panelTitle.getRight() < a.largePanel.getRight());
    constexpr int aboveUpperRow = 6;
    CHECK(a.panelTitle.getY() >= a.controls.getY() + aboveUpperRow + look::size::touchTarget);
    CHECK(a.panelTitle.contains(a.shelf.withTop(a.panelTitle.getY()).withBottom(a.largePanel.getY())));
}

TEST_CASE("the row of a panel without a title begins where the title of another one does")
{
    const auto a = layout::areaBounds();
    CHECK(a.panelRow.getPosition() == a.panelTitle.getPosition());
    CHECK(a.panelRow.getBottom() == a.largePanel.getY());
    CHECK(a.panelTitle.contains(a.panelRow));
}

TEST_CASE("a large panel leaves the grid and controls in view")
{
    const auto a = layout::areaBounds();
    CHECK_FALSE(a.largePanel.intersects(a.grid));
    CHECK_FALSE(a.largePanel.intersects(a.controls));
    CHECK_FALSE(a.largePanel.intersects(a.writeView));
    CHECK(a.largePanel.contains(a.keyboard));
    CHECK(a.panelTitle.contains(a.synth.withRight(a.footerViews.getX())));
    CHECK(a.largePanel.contains(a.shelf.withTop(a.largePanel.getY())));
}

TEST_CASE("a warning about the sound covers the song's name and nothing else, in the smallest window and in others")
{
    AppModel model{std::make_unique<juce::PropertySet>()};
    PageView page{model};
    std::vector<juce::Component*> parts;
    addInnermost(parts, page);
    const auto isWarning = [](juce::Component* part) { return dynamic_cast<OverloadLine*>(part) != nullptr; };
    const auto found = std::ranges::find_if(parts, isWarning);
    REQUIRE(found != parts.end());
    auto& warning = **found;
    warning.setVisible(true);

    for (const juce::Point<int> size : {juce::Point{960, 600}, {1280, 800}, {1000, 900}, {2560, 1080}}) {
        page.setSize(size.x, size.y);
        const auto placeOf = [&](juce::Component& part) { return page.getLocalArea(&part, part.getLocalBounds()); };
        // Where parts touch between two pixels, as the logo does here, both have that pixel in their whole numbers.
        const auto exactPlaceOf = [&](juce::Component& part) {
            return page.getLocalArea(&part, part.getLocalBounds().toFloat()).reduced(0.01f);
        };
        CHECK(page.getLocalBounds().contains(placeOf(warning)));
        for (auto* part : parts) {
            INFO(part->getTitle());
            if (part->getTitle().startsWith("Song title"))
                CHECK(placeOf(warning) == placeOf(*part));
            else if (part != &warning && part->isVisible())
                CHECK_FALSE(exactPlaceOf(warning).intersects(exactPlaceOf(*part)));
        }
    }
}
