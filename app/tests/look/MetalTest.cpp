#include "app.h"
#include "look/Metal.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <vector>

using namespace iconsequence;

namespace {
constexpr float corner = 6.0f;
const auto behind = juce::Colours::darkmagenta;

juce::Image polished(juce::Rectangle<float> area, juce::Colour fill, const look::Shine& shine)
{
    const auto size = area.expanded(area.getX()).toNearestInt();
    juce::Image image{juce::Image::RGB, size.getWidth(), size.getHeight(), true};
    juce::Graphics g{image};
    g.fillAll(behind);
    g.setColour(fill);
    g.fillRoundedRectangle(area, corner);
    look::drawPolish(g, area, corner, shine);
    return image;
}

// Down the middle of a surface, from its upper edge to the lower one.
std::vector<float> brightnessDown(const juce::Image& image, juce::Rectangle<int> area)
{
    std::vector<float> values;
    for (int y = area.getY(); y < area.getBottom(); ++y)
        values.push_back(image.getPixelAt(area.getCentreX(), y).getPerceivedBrightness());
    return values;
}
} // namespace

TEST_CASE("a polished area of any size and colour is light at both edges and dark across the middle")
{
    for (const auto& area : {juce::Rectangle{4.0f, 4.0f, 33.0f, 13.0f}, juce::Rectangle{4.0f, 4.0f, 64.0f, 48.0f},
                             juce::Rectangle{4.0f, 4.0f, 170.0f, 128.0f}})
        for (const auto fill : {look::colour::control, look::noteFill(Pitch{69}), juce::Colours::orange}) {
            CAPTURE(area.getWidth());
            CAPTURE(fill.toString());
            const auto down = brightnessDown(polished(area, fill, {}), area.toNearestInt());
            const auto at = [&](float share) {
                return down[static_cast<size_t>(share * static_cast<float>(down.size()))];
            };
            const auto plain = fill.getPerceivedBrightness();
            CHECK(at(0.02f) > plain);
            CHECK(at(0.45f) < plain);
            CHECK(at(0.98f) > plain);
            CHECK(at(0.45f) == doctest::Approx(*std::ranges::min_element(down)).epsilon(0.15));
        }
}

TEST_CASE("the strength of a shine goes from nothing to all of it")
{
    const juce::Rectangle area{4.0f, 4.0f, 64.0f, 48.0f};
    const auto fill = look::colour::control;
    const auto differenceAt = [&](float strength) {
        const auto image = polished(area, fill, {.strength = strength}).getPixelAt(36, 5);
        return image.getPerceivedBrightness() - fill.getPerceivedBrightness();
    };
    CHECK(differenceAt(0) == doctest::Approx(0));
    CHECK(differenceAt(0.5f) > 0.1f);
    CHECK(differenceAt(1) > differenceAt(0.5f) + 0.1f);
}

TEST_CASE("a shine stays inside the round corners of its area")
{
    const juce::Rectangle area{4.0f, 4.0f, 64.0f, 48.0f};
    const auto image = polished(area, look::colour::control, {});
    for (const auto& outside : {juce::Point{4, 4}, juce::Point{67, 4}, juce::Point{4, 51}, juce::Point{67, 51},
                                juce::Point{36, 3}, juce::Point{36, 52}, juce::Point{3, 28}, juce::Point{68, 28}})
        CHECK(image.getPixelAt(outside.x, outside.y) == behind);
}

TEST_CASE("the look knows what the arpeggiator of each instrument runs through")
{
    Song song;
    song.instruments.resize(4);
    const auto set = [&](size_t index, const std::string& control, const ControlValue& value) {
        song.instruments[index].controls[control] = value;
    };
    set(1, "arpeggio", std::string{"on"});
    set(2, "arpeggio", std::string{"on"});
    set(2, "arpeggio_1", -5.0);
    set(2, "arpeggio_2", std::string{"off"});
    set(2, "arpeggio_4", 7.0);
    set(2, "arpeggio_5", 7.0);
    set(3, "arpeggio", std::string{"on"});
    set(3, "arpeggio_1", std::string{"off"});
    set(0, "arpeggio_2", 4.0); // Its Arp is off.
    const auto arps = look::instrumentArps(song);
    CHECK(arps[0].empty());
    CHECK(arps[1] == std::vector{0});
    CHECK(arps[2] == std::vector{-5, 7, 7});
    CHECK(arps[3] == std::vector{0});
    CHECK(arps[4].empty());
}
