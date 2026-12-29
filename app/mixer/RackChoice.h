#pragma once

#include "PlaceOfEffect.h"

namespace iconsequence::mixer {

// The buttons at the left end of the shelf that choose which rack stands on it. FX 1 to 8 and Master are at the top,
// and below them each four tracks. A finger can hit each of them, also in the smallest window.
class RackChoice final : public juce::Component {
public:
    RackChoice();

    void show(Rack);
    void focusChosen();
    std::function<void(Rack)> onChoose; // Also the one that is chosen already.
    std::optional<Rack> rackAt(juce::Point<int>) const;

    void resized() override;

    static int width(); // Of all of them side by side.
    static juce::String titleOf(Rack); // Of anything that chooses this rack, as the tooltip.
    static juce::String tooltipOf(Rack);

private:
    juce::OwnedArray<juce::TextButton> buttons;
    Rack chosen = Rack::tracks;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RackChoice)
};

} // namespace iconsequence::mixer
