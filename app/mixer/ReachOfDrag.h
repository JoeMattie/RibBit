#pragma once

#include "EffectShelf.h"
#include "RackChoice.h"

namespace iconsequence::mixer {

// Brings other places into view for an effect that is being dragged. When it is held over the button of a rack for a
// moment, that rack comes. At the left or right edge of the shelf, the shelf slides on.
class ReachOfDrag final : private juce::Timer {
public:
    ReachOfDrag(EffectShelf&, const RackChoice&);

    std::function<void(Rack)> onShowRack;
    std::function<void()> onSlide;

    void pointAt(juce::Point<float> onScreen);
    void stop();

    // The clock for how long the hand rests. Tests replace it, as DeliberatePress::millisecondsNow.
    static inline double (*millisecondsNow)() = juce::Time::getMillisecondCounterHiRes;

private:
    struct Goal {
        std::optional<Rack> rack;
        int direction = 0; // Of the shelf. Left is negative.
        bool operator==(const Goal&) const = default;
    };
    Goal goalAt(juce::Point<float> onScreen) const;
    void timerCallback() override;

    EffectShelf& shelf;
    const RackChoice& racks;
    Goal goal;
    double since = 0; // When the hand came there.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ReachOfDrag)
};

} // namespace iconsequence::mixer
