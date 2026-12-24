#include "app.h"

#include <doctest/doctest.h>

#include <vector>

using namespace iconsequence;

namespace {
std::vector<juce::Rectangle<int>> everyArea()
{
    const auto a = layout::areaBounds();
    return {a.files, a.songs, a.grid, a.controls, a.options, a.synth, a.keyboard, a.soundBar};
}
} // namespace

TEST_CASE("areas fill the page without touching each other or the edge")
{
    const juce::Rectangle<int> page{layout::pageWidth, layout::pageHeight};
    const auto areas = everyArea();

    for (size_t i = 0; i < areas.size(); ++i) {
        CHECK(page.reduced(look::size::gap).contains(areas[i]));
        for (size_t j = i + 1; j < areas.size(); ++j)
            CHECK_FALSE(areas[i].expanded(look::size::gap / 2).intersects(areas[j].expanded(look::size::gap / 2)));
    }
}

// app/README.md promises these sizes to the people who build the areas.
TEST_CASE("areas have the sizes their builders were promised")
{
    const auto a = layout::areaBounds();
    CHECK(a.grid.getWidth() == 1264);
    CHECK(a.grid.getHeight() == 328);
    CHECK(a.controls.getWidth() == 1264);
    CHECK(a.controls.getHeight() == 104);
    CHECK(a.keyboard.getWidth() == 912);
    CHECK(a.keyboard.getHeight() == 140);
    CHECK(a.synth.getWidth() == 912);
    CHECK(a.synth.getHeight() == 56);
    CHECK(a.options.getWidth() == 344);
    CHECK(a.options.getHeight() == 240);
    CHECK(a.songs.getWidth() == 976);
    CHECK(a.songs.getHeight() == 88);
    CHECK(a.files.getWidth() == 280);
    CHECK(a.files.getHeight() == 88);
    CHECK(a.soundBar.getWidth() == 912);
    CHECK(a.soundBar.getHeight() == 28);
}

TEST_CASE("a window covers everything below the top row")
{
    const auto a = layout::areaBounds();
    CHECK(a.window.getWidth() == 1264);
    CHECK(a.window.getHeight() == 688);
    CHECK_FALSE(a.window.intersects(a.files));
    CHECK_FALSE(a.window.intersects(a.songs));
    for (const auto& area : {a.grid, a.controls, a.options, a.synth, a.keyboard, a.soundBar, a.largePanel})
        CHECK(a.window.contains(area));
}

TEST_CASE("a large panel leaves the grid and controls in view")
{
    const auto a = layout::areaBounds();
    CHECK_FALSE(a.largePanel.intersects(a.grid));
    CHECK_FALSE(a.largePanel.intersects(a.controls));
    CHECK(a.largePanel.contains(a.keyboard));
    CHECK(a.largePanel.contains(a.synth));
    CHECK(a.largePanel.contains(a.options));
}
