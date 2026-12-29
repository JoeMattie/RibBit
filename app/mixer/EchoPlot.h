#pragma once

#include "TwoSidedPlot.h"

namespace iconsequence::mixer {

// The ground under the echoes of a delay: a line of steps.
class EchoPlot final : public TwoSidedPlot {
public:
    static constexpr int steps = 32; // Twice the longest time, so the first two echoes always have a place.

    using TwoSidedPlot::TwoSidedPlot;

    float xOf(float stepsAfterSound) const { return area().getX() + beforeSound + stepsAfterSound * stepWidth(); }
    float stepWidth() const;

    void paint(juce::Graphics&, const SentHistory&) const;

private:
    static constexpr float beforeSound = 24;

    void paintSound(juce::Graphics&, const SentHistory&) const;
    void paintScale(juce::Graphics&) const;
};

} // namespace iconsequence::mixer
