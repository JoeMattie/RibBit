#pragma once

#include "../grid/RaisedKey.h"
#include "KeyLayout.h"

namespace iconsequence {

/// The overview: the whole range in small, with a frame round the keys that can be played now. Drag it to reach others.
/// The layout of the keys says what it looks like, so that both always agree.
class KeyRange final : public juce::Component, public juce::SettableTooltipClient {
public:
    explicit KeyRange(const KeyLayout&);

    /// The frame was dragged to have this key in its middle.
    std::function<void(Pitch middle)> onMove;

    void show(const KeyLayout&, Pitch start);

    void refresh();

    void paint(juce::Graphics&) override;

private:
    void mouseDown(const juce::MouseEvent& event) override { mouseDrag(event); }
    void mouseDrag(const juce::MouseEvent&) override;

    juce::Rectangle<float> keysOnScreen() const;
    int wideKeyCount() const { return layout->wideKeyOf(Pitch(Pitch::highest)) + 1; }

    const KeyLayout* layout = nullptr;
    Pitch first{Pitch::lowest};
    grid::Pixels pixels; // As when it was last drawn.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KeyRange)
};

} // namespace iconsequence
