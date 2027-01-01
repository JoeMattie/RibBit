#include "ValueSlider.h"
#include "NumberControl.h"

namespace iconsequence {

namespace {
constexpr int travel = 134, inset = 10, dragWidth = travel + 2 * inset, openWidth = dragWidth + 36;
constexpr int sliderGap = 4;

void distribute(const std::vector<juce::Component*>& parts, int first, int count, juce::Rectangle<int> area)
{
    const auto edge = [&](int i) { return area.getX() + (area.getWidth() + sliderGap) * i / count; };
    for (int i = 0; i < count; ++i)
        parts[first + i]->setBounds(edge(i), area.getY(), edge(i + 1) - edge(i) - sliderGap, area.getHeight());
}
} // namespace

void ValueSliderRow::place(juce::Rectangle<int> bounds, std::vector<juce::Component*> buttons)
{
    for (auto* previous : parts)
        if (auto* value = dynamic_cast<NumberControl*>(previous);
            value && std::ranges::find(buttons, value) == buttons.end())
            value->footer->finish();
    if (active && std::ranges::find(buttons, active) == buttons.end()) {
        active = nullptr;
        anchor.reset();
    }
    area = bounds;
    parts = std::move(buttons);
    for (auto* part : parts) {
        if (auto* value = dynamic_cast<NumberControl*>(part); value && !value->footer) {
            value->footer = std::make_unique<ValueSlider>(*this, *value);
            value->addAndMakeVisible(*value->footer);
            // A quick second click on the revealed track still belongs to the same button.
            value->footer->addChildComponent(value->slider);
            value->footer->addChildComponent(value->number);
        }
    }
    layout();
}

void ValueSliderRow::open(NumberControl* next, std::optional<int> dragLeft)
{
    if (active && active != next && active->heldSlider())
        return;
    active = next;
    anchor = dragLeft;
    layout();
}

void ValueSliderRow::layout()
{
    const int count = static_cast<int>(parts.size());
    if (!active || count < 2) {
        distribute(parts, 0, count, area);
    } else {
        const int left = static_cast<int>(std::ranges::find(parts, active) - parts.begin());
        const int right = count - left - 1;
        const int width = anchor ? dragWidth : openWidth;
        const int x = anchor.value_or(area.getX() + (area.getWidth() - width) * left / (count - 1));
        distribute(parts, 0, left, area.withRight(x - sliderGap));
        active->setBounds(x, area.getY(), width, area.getHeight());
        distribute(parts, left + 1, right, area.withLeft(x + width + sliderGap));
    }
    for (auto* part : parts)
        if (auto* value = dynamic_cast<NumberControl*>(part))
            value->footer->refresh();
}

ValueSlider::ValueSlider(ValueSliderRow& owner, NumberControl& value)
    : ToolButton("", value.getName().upToFirstOccurrenceOf(" %", false, false), value.getName(), value.tooltip),
      row(owner),
      control(value),
      up("", juce::String::charToString(0x25b2), value.getName() + " up"),
      down("", juce::String::charToString(0x25bc), value.getName() + " down")
{
    onClick = [this] { row.open(expanded() ? nullptr : &control); };
    for (auto* step : {&up, &down}) {
        const int delta = step == &up ? 1 : -1;
        step->setMargins({});
        step->setRepeatSpeed(400, 60);
        step->onClick = [this, delta] {
            control.endRunOfWheel();
            control.change(control.value() + delta);
        };
        addChildComponent(step);
    }
}

void ValueSlider::refresh()
{
    setBounds(control.getLocalBounds());
    const bool persistent = expanded() && !row.anchor;
    const auto enable = [](ToolButton& step, bool available) {
        if (!available && step.hasKeyboardFocus(false))
            step.giveAwayKeyboardFocus();
        step.setEnabled(available);
    };
    enable(up, control.value() < control.range.highest);
    enable(down, control.value() > control.range.lowest);
    up.setVisible(persistent);
    down.setVisible(persistent);
    up.setBounds(dragWidth, 2, 32, getHeight() / 2 - 3);
    down.setBounds(dragWidth, getHeight() / 2 + 1, 32, getHeight() / 2 - 3);
    control.slider.setVisible(persistent);
    control.number.setVisible(persistent);
    if (persistent) {
        control.slider.setBounds(0, getHeight() - 24, dragWidth, 20);
        control.number.setBounds(100, 2, 44, 18);
    }
    repaint();
}

int ValueSlider::position(int value) const
{
    return inset + juce::roundToInt(travel * control.slider.valueToProportionOfLength(value));
}

void ValueSlider::paintButton(juce::Graphics& g, bool hovered, bool pressed)
{
    paintBody(g, hovered, pressed);
    g.setColour(look::colour::text.withMultipliedAlpha(isEnabled() ? 1.0f : 0.4f));
    auto label = getLocalBounds().reduced(2, 4);
    auto value = control.slider.getTextFromValue(control.value());
    if (control.getName().endsWithChar('%'))
        value += "%";
    if (!expanded()) {
        g.setFont(look::font::label());
        g.drawFittedText(getButtonText(), label.removeFromBottom(14), juce::Justification::centred, 1);
        g.setFont(look::font::readout());
        g.drawFittedText(value, label, juce::Justification::centred, 1);
        return;
    }
    g.setFont(look::font::label().boldened());
    g.drawText(getButtonText(), inset, 2, 86, 18, juce::Justification::centredLeft);
    if (!row.anchor)
        return;
    g.drawText(value, inset, 2, travel, 18, juce::Justification::centredRight);
    const float x = static_cast<float>(position(control.value()));
    const float y = static_cast<float>(getHeight() - 14);
    g.setColour(look::colour::page);
    g.fillRoundedRectangle(inset, y - 6.0f, travel, 12, 3);
    g.setColour(look::colour::active);
    g.fillRoundedRectangle(inset, y - 6.0f, x - inset, 12, 3);
    g.setColour(look::colour::text);
    g.fillRoundedRectangle(x - 5.0f, y - 10.0f, 10, 20, 2);
}

void ValueSlider::mouseDown(const juce::MouseEvent& event)
{
    if (!isEnabled() || finger || row.anchor || (row.active && row.active->heldSlider()) ||
        !event.mods.isLeftButtonDown())
        return;
    finger = event.source;
    pressX = event.getEventRelativeTo(control.getParentComponent()).x;
    before = control.value();
    gesture = Gesture::pressed;
    escape.pressed();
}

void ValueSlider::mouseDrag(const juce::MouseEvent& event)
{
    if (finger != event.source)
        return;
    // Opening moves this button under the pointer. Measure both events in the unmoving row.
    const int dx = event.getEventRelativeTo(control.getParentComponent()).x - pressX;
    if (gesture == Gesture::pressed && std::abs(dx) >= 3) {
        gesture = Gesture::temporary;
        control.slider.onDragStart();
        row.open(&control, pressX - position(before));
    }
    if (gesture == Gesture::temporary) {
        const int range = control.range.highest - control.range.lowest;
        control.change(before + juce::roundToInt(static_cast<double>(dx) * range / travel));
    }
}

void ValueSlider::mouseUp(const juce::MouseEvent& event)
{
    if (finger != event.source)
        return;
    const bool tapped = gesture == Gesture::pressed && contains(event.getPosition());
    finish();
    if (tapped)
        onClick();
}

void ValueSlider::finish()
{
    up.endPress();
    down.endPress();
    if (!finger)
        return;
    escape.released();
    finger.reset();
    const auto last = std::exchange(gesture, Gesture::idle);
    if (last == Gesture::temporary) {
        control.slider.onDragEnd();
        row.open(nullptr);
    }
}

void ValueSlider::cancel()
{
    if (gesture == Gesture::temporary)
        control.slider.onTakeBack(before);
    finish();
}

} // namespace iconsequence
