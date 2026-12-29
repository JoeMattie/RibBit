#pragma once

#include "TwoSidedPlot.h"

namespace iconsequence::mixer {

// The ground under a reverb: a line of time. It always shows the same time, and short times get more room, as low tones
// do in an EQ. So a gap of a few milliseconds can be seen beside a reverb of five seconds.
class WavePlot final : public TwoSidedPlot {
public:
    static constexpr float longest = 6.5f; // In seconds: the longest Gap with Sync, and then the longest Length.

    using TwoSidedPlot::TwoSidedPlot;

    // The bar of the sound stands before the line begins, so that it covers no point.
    float xOfSound() const { return area().getX() + 12; }
    float xOf(float seconds) const;
    float timeAt(float x) const;

    void paint(juce::Graphics&) const;

private:
    float width() const;

    static constexpr float beforeBegin = 30;
};

} // namespace iconsequence::mixer
