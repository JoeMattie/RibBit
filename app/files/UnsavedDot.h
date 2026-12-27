#pragma once

namespace iconsequence {

// The dot for unsaved changes, at the left of this row. Returns the room that is left for the words beside it.
inline juce::Rectangle<int> drawUnsavedDot(juce::Graphics& g, juce::Rectangle<int> row)
{
    constexpr float dotSize = 10.0f;
    constexpr int dotWidth = 18;
    const auto dot = row.removeFromLeft(dotWidth).toFloat().withTrimmedRight(dotWidth - dotSize);
    g.setColour(look::colour::warning);
    g.fillEllipse(dot.withSizeKeepingCentre(dotSize, dotSize));
    return row;
}

} // namespace iconsequence
