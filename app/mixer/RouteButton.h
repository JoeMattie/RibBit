#pragma once

#include "PlaceOfEffect.h"

namespace iconsequence::mixer {

// Stands between an effect and its preset and says how the sound goes through that effect: "Insert", or "Send to" and
// below it where to. A press opens the list to choose from. Where there is only one way, it is gray and keeps its place.
class RouteButton final : public juce::Button {
public:
    static constexpr int width = 92;

    RouteButton();

    void show(const Song&, int place);

private:
    void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;

    juce::String above, words; // Nothing stands above "Insert".

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RouteButton)
};

} // namespace iconsequence::mixer
