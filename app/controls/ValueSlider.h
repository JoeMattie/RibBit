#pragma once

#include "ToolButton.h"
#include "EscapeWhileHeld.h"

namespace iconsequence {

class NumberControl;

/// The caller supplies the visible buttons in order, in the space before navigation.
/// Keep the row alive as long as its number controls.
class ValueSliderRow {
public:
    void place(juce::Rectangle<int>, std::vector<juce::Component*> buttons);

private:
    friend class ValueSlider;
    void open(NumberControl*, std::optional<int> dragLeft = {});
    void layout();

    juce::Rectangle<int> area;
    std::vector<juce::Component*> parts;
    NumberControl* active = nullptr;
    std::optional<int> anchor;
};

class ValueSlider final : public ToolButton {
public:
    ValueSlider(ValueSliderRow&, NumberControl&);
    void refresh();
    void finish();

private:
    bool expanded() const { return row.active == &control; }
    void paintButton(juce::Graphics&, bool, bool) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void cancel();
    int position(int value) const;
    void moveTo(int x);

    ValueSliderRow& row;
    NumberControl& control;
    juce::TextButton up, down;
    enum class Gesture { idle, pressed, track, temporary };
    Gesture gesture = Gesture::idle;
    int pressX = 0, before = 0;
    std::optional<juce::MouseInputSource> finger;
    EscapeWhileHeld escape{*this, [this] { cancel(); }};
};

} // namespace iconsequence
