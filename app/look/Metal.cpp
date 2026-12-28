#include "Metal.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace iconsequence::look {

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

float lightAt(float across, float lightsInWidth)
{
    constexpr float firstLight = 0.5f;
    return std::cos(2 * std::numbers::pi_v<float> * lightsInWidth * across + firstLight);
}

Lights::Lights(std::span<const int> pitches)
{
    constexpr float fewest = 1.5f, moreForEachSemitone = 0.26f; // As few as lightAt() has.
    if (std::ranges::adjacent_find(pitches, std::ranges::not_equal_to{}) == pitches.end()) {
        places.push_back({.across = 0, .lightsPerWidth = fewest, .lightsBefore = 0});
        return;
    }
    const auto lowest = std::min(0, *std::ranges::min_element(pitches));
    for (const auto pitch : pitches) {
        const auto across = (static_cast<float>(places.size()) + 0.5f) / static_cast<float>(pitches.size());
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
    return lightAt(from.lightsBefore + distance * (from.lightsPerWidth + change * distance / 2), 1);
}

} // namespace iconsequence::look
