#include "Metal.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace iconsequence::look {

namespace {
struct Stop {
    float at, amount;
};

juce::Point<float> placeOf(const Slope& slope, float value)
{
    return slope.zero + slope.perUnit * (value / slope.perUnit.getDistanceSquaredFromOrigin());
}

// What is polished.
struct Surface {
    juce::Rectangle<float> area;
    float corner, strength;
};

// One colour over the whole surface, more of it in some places than in others.
void drawLayer(juce::Graphics& g, const Surface& surface, const Slope& slope, juce::Colour colour,
               std::span<const Stop> stops)
{
    const auto first = stops.front(), last = stops.back();
    const auto colourAt = [&](const Stop& stop) { return colour.withAlpha(stop.amount * surface.strength); };
    juce::ColourGradient layer{colourAt(first), placeOf(slope, first.at), colourAt(last), placeOf(slope, last.at),
                               false};
    for (const auto& stop : stops.subspan(1, stops.size() - 2))
        layer.addColour(static_cast<double>((stop.at - first.at) / (last.at - first.at)), colourAt(stop));
    g.setGradientFill(layer);
    g.fillRoundedRectangle(surface.area, surface.corner);
}

// A light band above, a dark one across the middle, where a name stands, and a light one below, as in chrome.
void drawBands(juce::Graphics& g, const Surface& surface)
{
    constexpr std::array above{Stop{-0.2f, 0.9f}, Stop{0.07f, 0.6f}, Stop{0.2f, 0.16f}, Stop{0.32f, 0.0f}};
    constexpr std::array middle{Stop{0.16f, 0.0f}, Stop{0.36f, 0.16f}, Stop{0.4f, 0.5f}, Stop{0.6f, 0.36f},
                                Stop{0.8f, 0.04f}};
    constexpr std::array below{Stop{0.76f, 0.0f}, Stop{0.92f, 0.55f}, Stop{1.2f, 0.75f}};
    const auto down = downMetal(surface.area, 7.0f);
    drawLayer(g, surface, down, juce::Colours::white, above);
    drawLayer(g, surface, down, juce::Colours::black, middle);
    drawLayer(g, surface, down, juce::Colours::white, below);
}

void drawLights(juce::Graphics& g, const Surface& surface, const Lights& all)
{
    constexpr size_t count = 129; // Enough for lights that are as close together as they can be.
    const auto light = all.areCalm() ? 0.12f : 0.42f, shadow = 0.85f * light;
    const auto across = acrossMetal(surface.area);
    const auto first = across.at(surface.area.getTopLeft()), last = across.at(surface.area.getBottomRight());
    std::array<Stop, count> lights, shadows;
    for (size_t index = 0; index < count; ++index) {
        const auto at = first + (last - first) * static_cast<float>(index) / static_cast<float>(count - 1);
        lights[index] = {at, light * std::max(0.0f, all.at(at))};
        shadows[index] = {at, shadow * std::max(0.0f, -all.at(at))};
    }
    drawLayer(g, surface, across, juce::Colours::white, lights);
    drawLayer(g, surface, across, juce::Colours::black, shadows);
}
} // namespace

Slope downMetal(juce::Rectangle<float> area, float degrees)
{
    return {{area.getCentreX(), area.getY()},
            juce::Point{std::tan(juce::degreesToRadians(degrees)), 1.0f} / area.getHeight()};
}

Slope acrossMetal(juce::Rectangle<float> area)
{
    const auto lean = std::tan(juce::degreesToRadians(22.0f));
    const auto zero = area.getBottomLeft().translated(-lean / 4 * area.getWidth(), 0);
    return {zero, juce::Point{1.0f, lean} / area.getWidth()};
}

Lights::Lights(std::span<const int> pitches)
{
    constexpr float fewest = 1.5f, moreForEachSemitone = 0.26f;
    if (std::ranges::adjacent_find(pitches, std::ranges::not_equal_to{}) == pitches.end()) {
        places.push_back({.across = 0, .lightsPerWidth = fewest, .lightsBefore = 0});
        return;
    }
    const auto lowest = std::min(0, *std::ranges::min_element(pitches));
    for (const auto pitch : pitches) {
        const auto count = static_cast<float>(places.size()), across = (count + 0.5f) / static_cast<float>(pitches.size());
        const auto lights = fewest + moreForEachSemitone * static_cast<float>(pitch - lowest);
        const auto before = places.empty() ? Place{0, lights, 0} : places.back();
        const auto between = (across - before.across) * (before.lightsPerWidth + lights) / 2;
        places.push_back({across, lights, before.lightsBefore + between});
    }
}

// Between two pitches the distance changes evenly. Before the first one and after the last it stays.
float Lights::at(float across) const
{
    const auto after = std::ranges::find_if(places, [&](const Place& place) { return place.across > across; });
    const auto& from = after == places.begin() ? *after : *std::prev(after);
    const auto change = after == places.begin() || after == places.end()
                            ? 0.0f
                            : (after->lightsPerWidth - from.lightsPerWidth) / (after->across - from.across);
    const auto distance = across - from.across;
    const auto lights = from.lightsBefore + distance * (from.lightsPerWidth + change * distance / 2);
    constexpr float firstLight = 0.5f;
    return std::cos(2 * std::numbers::pi_v<float> * lights + firstLight);
}

void drawPolish(juce::Graphics& g, juce::Rectangle<float> area, float corner, const Shine& shine)
{
    if (area.isEmpty() || shine.strength <= 0)
        return;
    const Surface surface{area, corner, shine.strength};
    drawBands(g, surface);
    drawLights(g, surface, Lights{shine.pitches});
}

} // namespace iconsequence::look
