#pragma once

#include "PianoLayout.h"

namespace iconsequence {

/// The whole piano in small, with a frame round the keys that can be played now. Drag it to reach others.
class KeyRange final : public juce::Component, public juce::SettableTooltipClient {
public:
    KeyRange();

    std::function<void(int firstWhiteKey)> onMove;

    void show(int firstWhiteKey);

    void paint(juce::Graphics&) override;

private:
    void mouseDown(const juce::MouseEvent& event) override { mouseDrag(event); }
    void mouseDrag(const juce::MouseEvent&) override;

    int first = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KeyRange)
};

} // namespace iconsequence
