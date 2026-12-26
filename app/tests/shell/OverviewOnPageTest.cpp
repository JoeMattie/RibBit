#include "../Messages.h"
#include "../controls/Rig.h"
#include "../grid/HiddenWindow.h"
#include "keyboard/KeyRange.h"

#include <cmath>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

struct PageWithTwoRows : Rig {
    PageWithTwoRows()
    {
        app.toggles.set(Toggle::twoRowKeyboard, true);
        deliverMessages();
    }

    KeyRange& overview() { return find<KeyRange>(page, "Range of the piano keys"); }
    juce::Rectangle<float> placeOfOverview()
    {
        return page.getLocalArea(&overview(), overview().getLocalBounds().toFloat());
    }

    PageView page{model};
};

/// Writes down which parts of a component have to be drawn again.
struct Repaints final : juce::CachedComponentImage {
    Repaints(juce::Component& componentToWatch, std::vector<juce::Rectangle<int>>& listOfParts)
        : component(componentToWatch), parts(listOfParts)
    {
    }

    void paint(juce::Graphics& g) override { component.paintEntireComponent(g, false); }
    bool invalidateAll() override { return invalidate(component.getLocalBounds()); }
    bool invalidate(const juce::Rectangle<int>& part) override
    {
        parts.push_back(part);
        return true;
    }
    void releaseResources() override {}

    juce::Component& component;
    std::vector<juce::Rectangle<int>>& parts;
};

bool isAlmostSame(juce::Colour one, juce::Colour other)
{
    constexpr int roundingError = 2;
    return std::abs(one.getRed() - other.getRed()) <= roundingError &&
           std::abs(one.getGreen() - other.getGreen()) <= roundingError &&
           std::abs(one.getBlue() - other.getBlue()) <= roundingError;
}

} // namespace

TEST_CASE("all keys of the overview of the two rows are equally wide in every window, to the pixel")
{
    PageWithTwoRows rig;
    rig.app.toggles.setRootAndScale({.scale = Scale::off}); // All keys are light, so they differ in nothing else.
    for (const auto& [width, height] : {std::pair{960, 600},
                                        {1000, 700},
                                        {1100, 690},
                                        {1187, 742}, // Almost 5 pixels for each key.
                                        {1280, 800},
                                        {1440, 900},
                                        {1920, 1200},
                                        {2560, 1600}}) {
        CAPTURE(width);
        rig.page.setSize(width, height);
        const auto image = rig.page.createComponentSnapshot(rig.page.getLocalBounds());
        const auto place = rig.placeOfOverview();
        const int keyWidth = static_cast<int>((place.getWidth() + 0.01f) / 85);
        CHECK(keyWidth >= 4);

        const int lowest = static_cast<int>(place.getBottom() + 0.01f) - 1;
        int left = static_cast<int>(std::ceil(place.getX()));
        while (left < image.getWidth() && isAlmostSame(image.getPixelAt(left, lowest), look::colour::panel))
            ++left;
        const float nameHeight = 15 * place.getHeight() / 44;
        const int highest = juce::roundToInt(place.getY() + nameHeight) + 1;

        // The frame lies round the keys 11 to 35. The top row ends with key 79.
        const auto repeats = [&](int y, int fromKey, int toKey) {
            for (int x = left + fromKey * keyWidth; x < left + (toKey - 1) * keyWidth; ++x)
                if (!isAlmostSame(image.getPixelAt(x, y), image.getPixelAt(x + keyWidth, y)))
                    return false;
            return true;
        };
        for (const int y : {highest, lowest}) {
            CAPTURE(y);
            CHECK(repeats(y, 1, 10));
            CHECK(repeats(y, 37, 79));
            CHECK_FALSE(isAlmostSame(image.getPixelAt(left + 40 * keyWidth - 1, lowest),
                                     image.getPixelAt(left + 40 * keyWidth + 1, lowest)));
        }
    }
}

TEST_CASE("the overview is drawn again when something in it changes, and not while the song plays")
{
    PageWithTwoRows rig;
    HiddenWindow window{rig.page};
    for (int step = 0; step < stepCount; step += 2)
        rig.put(0, step, noteWith(60));
    std::vector<juce::Rectangle<int>> parts;
    rig.page.setCachedComponentImage(new Repaints{rig.page, parts});
    const auto redrawsOverviewWhen = [&](const std::function<void()>& change) {
        deliverMessages();
        parts.clear();
        change();
        deliverMessages();
        const auto place = rig.placeOfOverview().toNearestInt();
        return std::ranges::any_of(parts, [&](const auto& part) { return part.intersects(place); });
    };

    CHECK_FALSE(redrawsOverviewWhen([&] {
        rig.app.workspace.togglePlay();
        rig.playStepByStep(2 * stepCount);
    }));
    CHECK(parts.size() >= 2u * stepCount); // The grid was.
    CHECK_FALSE(redrawsOverviewWhen([&] { rig.app.toggles.set(Toggle::moveCursorAfterNote, true); }));
    CHECK_FALSE(redrawsOverviewWhen([&] { rig.app.toggles.setRootAndScale(rig.app.toggles.rootAndScale()); }));

    CHECK(redrawsOverviewWhen([&] { rig.app.toggles.setRootAndScale({.root = 2}); }));
    CHECK(redrawsOverviewWhen([&] { rig.app.toggles.setRootAndScale({.root = 2, .scale = Scale::minor}); }));
    CHECK(redrawsOverviewWhen([&] { click(rig.page, "Octave up"); }));
    CHECK(redrawsOverviewWhen([&] { rig.app.toggles.set(Toggle::twoRowKeyboard, false); }));
}

TEST_CASE("the end dots of the overview stay inside its place at every window width, at 1x and at 2x")
{
    PageWithTwoRows rig;
    rig.app.toggles.setRootAndScale({.scale = Scale::off}); // Every octave looks the same, so the end dots can be compared with the inner ones.
    const auto isGold = [](juce::Colour colour) {
        return colour.getRed() > colour.getBlue() + 6 && colour.getGreen() > colour.getBlue() + 3 &&
               colour.getRed() > 50;
    };
    const auto check = [&](int width, int height) {
        rig.page.setSize(width, height);
        for (const float times : {1.0f, 2.0f}) {
            CAPTURE(width);
            CAPTURE(height);
            CAPTURE(times);
            const auto place = rig.placeOfOverview();
            const auto grab = place.getSmallestIntegerContainer().expanded(8, 2).getIntersection(rig.page.getLocalBounds());
            const auto image = rig.page.createComponentSnapshot(grab, true, times);
            const int bottomFrom = juce::jlimit(
                0, image.getHeight(),
                static_cast<int>(std::floor((place.getY() + 0.72f * place.getHeight() - static_cast<float>(grab.getY())) * times)));

            std::vector<int> goldColumns;
            for (int x = 0; x < image.getWidth(); ++x)
                for (int y = bottomFrom; y < image.getHeight(); ++y)
                    if (isGold(image.getPixelAt(x, y))) {
                        goldColumns.push_back(x);
                        break;
                    }

            struct Group {
                int first, last;
            };
            std::vector<Group> groups;
            for (const int x : goldColumns) {
                if (groups.empty() || x > groups.back().last + 2)
                    groups.push_back({x, x});
                else
                    groups.back().last = x;
            }
            REQUIRE(groups.size() == 8); // One for each C of the bottom row.

            const int spacing = groups[2].first - groups[1].first;
            REQUIRE(spacing > 0);
            const int octaveShift = 12 * juce::roundToInt(static_cast<float>(spacing) / 12.0f);

            const auto checkEnd = [&](int inner, int shift) {
                bool foundPixel = false;
                for (int x = groups[inner].first; x <= groups[inner].last; ++x)
                    for (int y = bottomFrom; y < image.getHeight(); ++y) {
                        if (!isGold(image.getPixelAt(x, y)))
                            continue;
                        foundPixel = true;
                        const int endX = x + shift;
                        const float placeX = static_cast<float>(grab.getX()) + (static_cast<float>(endX) + 0.5f) / times;
                        const float placeY = static_cast<float>(grab.getY()) + (static_cast<float>(y) + 0.5f) / times;
                        REQUIRE(place.contains(placeX, placeY));
                        REQUIRE(endX >= 0);
                        REQUIRE(endX < image.getWidth());
                    }
                CHECK(foundPixel);
            };
            checkEnd(1, -octaveShift); // C-0 against C-1.
            checkEnd(6, octaveShift);  // C-7 against C-6.
        }
    };

    check(1664, 1040);
    for (int width = 960; width <= 2560; ++width)
        check(width, (width * 5 + 4) / 8);
}
