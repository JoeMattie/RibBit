#include "TestGrid.h"

#include <doctest/doctest.h>

#include <vector>

using namespace iconsequence;
using grid::GridLayout;

namespace {
// The page gives no access to its areas, so this looks for the grid in it.
GridArea* findGrid(juce::Component& parent)
{
    for (auto* child : parent.getChildren()) {
        if (auto* grid = dynamic_cast<GridArea*>(child))
            return grid;
        if (auto* grid = findGrid(*child))
            return grid;
    }
    return nullptr;
}

struct WindowSize {
    int width, height;
};
// The smallest window, common sizes, a shape that leaves empty borders, and a 4K screen.
const std::vector windowSizes{WindowSize{960, 600},  WindowSize{1024, 640},  WindowSize{1280, 800},
                              WindowSize{1366, 768}, WindowSize{1600, 1000}, WindowSize{1920, 1080},
                              WindowSize{3840, 2160}};
} // namespace

TEST_CASE("every slot is in view, and a tap on it finds it, at every window size")
{
    AppModel model{std::make_unique<juce::PropertySet>()};
    PageView window{model};
    auto* area = findGrid(window);
    REQUIRE(area != nullptr);
    window.setVisible(true); // Without a desktop window, so nothing appears.

    for (const auto [width, height] : windowSizes) {
        CAPTURE(width);
        window.setSize(width, height);
        const auto scale = static_cast<float>(juce::jmin(width / 1280.0, height / 800.0));

        for (int track = 0; track < trackCount; ++track)
            for (int step = 0; step < stepCount; ++step) {
                const SlotPosition slot{track, step};
                const auto bounds = area->slotPlaces().slot(slot);
                const auto topLeft = window.getLocalPoint(area, bounds.getTopLeft());
                const auto bottomRight = window.getLocalPoint(area, bounds.getBottomRight());

                CHECK(window.getLocalBounds().toFloat().expanded(0.01f).contains({topLeft, bottomRight}));
                CHECK(bottomRight.x - topLeft.x == doctest::Approx(39 * scale).epsilon(0.001));
                CHECK(bottomRight.y - topLeft.y == doctest::Approx(24.375 * scale).epsilon(0.001));

                // One page unit inside opposite corners, so that neighbours cannot be mixed up.
                for (const auto corner : {topLeft.translated(scale, scale), bottomRight.translated(-scale, -scale)}) {
                    CHECK(window.getComponentAt(corner) == area);
                    CHECK(area->slotPlaces().slotAt(area->getLocalPoint(&window, corner)) == slot);
                }
            }
    }
}

TEST_CASE("a line parts the tracks of one pattern from the next, and a tap on it finds a slot beside it")
{
    const GridLayout places{{0, 0, 1264, 412}};
    for (int track = 0; track + 1 < trackCount; ++track) {
        CAPTURE(track);
        const auto bottom = places.slot({track, 0}).getBottom();
        const auto top = places.slot({track + 1, 0}).getY();
        const bool endsGroup = (track + 1) % tracksInPattern == 0;
        CHECK(top - bottom == doctest::Approx(endsGroup ? GridLayout::groupGap : 0.0f));
        if (endsGroup) {
            const auto line = places.lineUnderGroup(rowOf(track));
            CHECK(line.getY() == doctest::Approx(bottom));
            CHECK(line.getBottom() == doctest::Approx(top));
            CHECK(places.slotAt({100, line.getCentreY()})->track == track);
        }
    }
    CHECK(places.slots(SlotRect::wholeGrid()).getBottom() == doctest::Approx(412));
}

TEST_CASE("the strip above and the track numbers are not slots")
{
    const GridLayout places{{0, 0, 1264, 412}};
    CHECK_FALSE(places.slotAt({100, 5}).has_value());
    CHECK_FALSE(places.slotAt({5, 100}).has_value());
    CHECK_FALSE(places.slotAt({-1, 100}).has_value());
    CHECK_FALSE(places.slotAt({100, 412}).has_value());

    CHECK(places.trackLabelAt({5, 16}) == 0);
    CHECK(places.trackLabelAt({5, 411}) == test::lastSlot.track);
    CHECK_FALSE(places.trackLabelAt({5, 5}).has_value());
    CHECK_FALSE(places.trackLabelAt({100, 100}).has_value());
}

TEST_CASE("a finger outside the grid counts as being on the nearest slot")
{
    const GridLayout places{{0, 0, 1264, 412}};
    CHECK(places.nearestSlot({-500, -500}) == SlotPosition{0, 0});
    CHECK(places.nearestSlot({5000, 5000}) == test::lastSlot);
    CHECK(places.nearestSlot({16 + 39 * 4 + 1, 5000}) == SlotPosition{test::lastSlot.track, 4});
}
