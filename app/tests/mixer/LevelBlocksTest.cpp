#include "app.h"
#include "mixer/LevelBlocks.h"

#include <doctest/doctest.h>

#include <cmath>

using namespace iconsequence;
using mixer::LevelBlocks;

namespace {
const juce::Rectangle area{2.0f, 2.0f, 13.0f, 144.0f}; // Inside a fader of the mixer.
} // namespace

TEST_CASE("a level is rounded to whole blocks, and any sound lights the lowest one")
{
    const LevelBlocks blocks{area, {}};
    REQUIRE(blocks.count() == 48);
    CHECK(blocks.litAt(0) == 0);
    CHECK(blocks.litAt(0.00001f) == 1);
    CHECK(blocks.litAt(0.25f) == 24);
    const auto atHeight = [&](float height) { return blocks.litAt(height * height); };
    CHECK(atHeight(24.4f / 48) == 24);
    CHECK(atHeight(24.6f / 48) == 25);
    CHECK(blocks.litAt(1) == 48);
    CHECK(blocks.litAt(1.5f) == 48);
}

TEST_CASE("the blocks go from green through yellow to red, and one that is off is dark")
{
    using namespace look::fixed;
    for (const float perUnit : {0.75f, 1.0f, 2.0f}) {
        CAPTURE(perUnit);
        const LevelBlocks blocks{area, {.perUnit = perUnit, .origin = {}}};
        CHECK(blocks.colourOf(0, true) == levelLow);
        CHECK(blocks.colourOf(blocks.count() / 2, true) == levelLow);
        CHECK(blocks.colourOf(blocks.count() - 1, true) == levelFull);
        const auto yellow = blocks.colourOf(blocks.count() * 76 / 100, true);
        CHECK(yellow.getRed() > 230);
        CHECK(yellow.getGreen() > 180);
        CHECK(yellow.getBlue() < 80);
        for (int index = 0; index < blocks.count(); ++index) {
            CAPTURE(index);
            CHECK(blocks.colourOf(index, false) != meterGround);
            CHECK(blocks.colourOf(index, false).getPerceivedBrightness() < 0.25f);
            CHECK(blocks.colourOf(index, true).getPerceivedBrightness() > 0.4f);
        }
    }
}

TEST_CASE("a small window has fewer blocks, and a sharp screen as many as any other")
{
    const auto count = [](float perUnit) { return LevelBlocks{area, {.perUnit = perUnit, .origin = {}}}.count(); };
    CHECK(count(0.75f) == 36);
    CHECK(count(1) == 48);
    CHECK(count(2) == 48);
    CHECK(count(3) == 48);
    for (float perUnit = 0.75f; perUnit < 4; perUnit += 0.01f) {
        CAPTURE(perUnit);
        CHECK(count(perUnit) >= 35);
        CHECK(count(perUnit) <= 57);
    }
}

TEST_CASE("all blocks and all gaps are equally high in whole pixels, in a window of any size")
{
    const auto isWhole = [](float pixels) { return std::abs(pixels - std::round(pixels)) < 0.01f; };
    for (float perUnit = 0.75f; perUnit < 4; perUnit += 0.05f)
        for (const juce::Point origin : {juce::Point{0.0f, 0.0f}, {91.35f, 230.6f}}) {
            CAPTURE(perUnit);
            CAPTURE(origin.y);
            const LevelBlocks blocks{area, {.perUnit = perUnit, .origin = origin}};
            const auto onScreen = [&](juce::Rectangle<float> part) { return part * perUnit + origin; };
            const auto lowest = onScreen(blocks.block(0));
            const float step = lowest.getY() - onScreen(blocks.block(1)).getY();
            CHECK(lowest.getHeight() > 1.9f);
            CHECK(step - lowest.getHeight() > 0.9f);
            CHECK(lowest.getHeight() > 1.4f * (step - lowest.getHeight()));
            for (int index = 0; index < blocks.count(); ++index) {
                const auto block = onScreen(blocks.block(index));
                CHECK(isWhole(block.getY()));
                CHECK(isWhole(block.getX()));
                CHECK(isWhole(block.getRight()));
                CHECK(std::abs(block.getHeight() - lowest.getHeight()) < 0.01f);
                CHECK(std::abs(block.getY() - (lowest.getY() - static_cast<float>(index) * step)) < 0.01f);
                CHECK(onScreen(area).expanded(0.1f).contains(block));
            }
            // They fill the area, up to less than one more of them.
            const float above = onScreen(blocks.block(blocks.count() - 1)).getY() - onScreen(area).getY();
            const float below = onScreen(area).getBottom() - lowest.getBottom();
            CHECK(above + below < step + 2);
            CHECK(std::abs(above - below) < 2.1f);
        }
}
