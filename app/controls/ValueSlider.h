#pragma once

#include "ToolButton.h"
#include "EscapeWhileHeld.h"

namespace iconsequence {

class NumberControl;

/// The caller supplies commands and applicable values in reading order.
/// Keep the row alive as long as its number controls.
class ValueSliderRow {
public:
    void setPlaybackArea(juce::Rectangle<int> bounds) { playbackArea = bounds; }
    void place(juce::Rectangle<int>, std::vector<juce::Component*> buttons);

private:
    friend class ValueSlider;
    void open(NumberControl*);

    juce::Rectangle<int> playbackArea;
    std::vector<juce::Component*> parts;
    NumberControl* active = nullptr;
    NumberControl* pressedValue = nullptr;
};

class ValueSlider final : public ToolButton {
public:
    ValueSlider(ValueSliderRow&, NumberControl&);
    void refresh();
    void finish();

private:
    friend class NumberControl;
    bool expanded() const { return row.active == &control; }
    void paintButton(juce::Graphics&, bool, bool) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void cancel();
    void dismiss();
    juce::Component& page() const;
    juce::String readout() const;

    ValueSliderRow& row;
    NumberControl& control;
    struct Editor final : juce::Component {
        explicit Editor(ValueSlider& button) : owner(button) {}
        ~Editor() override;
        void focusOfChildComponentChanged(FocusChangeType) override;
        void paint(juce::Graphics&) override;
        void mouseDown(const juce::MouseEvent&) override;
        void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        ValueSlider& owner;
        EscapeWhileHeld escape{owner, [this] { owner.dismiss(); }};
    } editor{*this};
    ToolButton up, down;
    struct VerticalTrack final : juce::Component {
        void showAt(juce::Component& page, juce::Point<float> point, float fraction);
        void paint(juce::Graphics&) override;
        juce::String value;
        float length = 0;
        juce::Point<float> bottom;
        float amount = 0;
    } track;
    enum class Gesture { idle, pressed, horizontal, vertical };
    Gesture gesture = Gesture::idle;
    juce::Point<float> press;
    int before = 0;
    std::optional<juce::MouseInputSource> finger;
    EscapeWhileHeld escape{*this, [this] { cancel(); }};
};

} // namespace iconsequence
