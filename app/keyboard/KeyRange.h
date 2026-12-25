#pragma once

#include "KeyLayout.h"

namespace iconsequence {

/// The whole piano in small, with a frame round the keys that can be played now. Drag it to reach others.
class KeyRange final : public juce::Component, public juce::SettableTooltipClient {
public:
    KeyRange();

    /// The frame was dragged to have this key in its middle.
    std::function<void(Pitch middle)> onMove;

    void show(KeySpan);

    void paint(juce::Graphics&) override;

private:
    void mouseDown(const juce::MouseEvent& event) override { mouseDrag(event); }
    void mouseDrag(const juce::MouseEvent&) override;

    KeySpan shown{Pitch(Pitch::lowest), Pitch(Pitch::highest)};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KeyRange)
};

} // namespace iconsequence
