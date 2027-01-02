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
    // Clone and Select hide an open value temporarily. Only losing the selection closes it.
    std::erase_if(buttons, [](auto* part) { return !part->isVisible(); });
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
    if ((pressedValue && pressedValue != next) || (active && active != next && active->heldSlider()))
        return;
    active = next;
    anchor = dragLeft;
    layout();
}

void ValueSliderRow::layout()
{
    const int count = static_cast<int>(parts.size());
    if (!active || !active->isVisible() || count < 2) {
        const int fixed = playbackArea.isEmpty() ? 0 : 4;
        distribute(parts, 0, count - fixed, area);
        distribute(parts, count - fixed, fixed, playbackArea);
    } else {
        const auto available = playbackArea.isEmpty() ? area : area.withRight(playbackArea.getRight());
        const int left = static_cast<int>(std::ranges::find(parts, active) - parts.begin());
        const int right = count - left - 1;
        const int width = anchor ? dragWidth : openWidth;
        const int spread = (available.getWidth() - width) * left / (count - 1);
        // A drag at zero Shuffle would otherwise push Half speed and Reverse out of the row.
        const int latest = available.getRight() - width - right * (look::size::touchTarget + sliderGap);
        const int x = std::min(anchor.value_or(available.getX() + spread), latest);
        distribute(parts, 0, left, area.withRight(x - sliderGap));
        active->setBounds(x, area.getY(), width, area.getHeight());
        distribute(parts, left + 1, right, available.withLeft(x + width + sliderGap));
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

juce::String ValueSlider::readout() const
{
    auto value = control.slider.getTextFromValue(control.value());
    if (control.getName().endsWithChar('%'))
        value += "%";
    return value;
}

void ValueSlider::paintButton(juce::Graphics& g, bool hovered, bool pressed)
{
    paintBody(g, hovered, pressed);
    g.setColour(look::colour::text.withMultipliedAlpha(isEnabled() ? 1.0f : 0.4f));
    auto label = getLocalBounds().reduced(2, 4);
    const auto value = readout();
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
    if (!isEnabled() || row.pressedValue || (row.active && row.active->heldSlider()) ||
        !event.mods.isLeftButtonDown())
        return;
    finger = event.source;
    row.pressedValue = &control;
    press = event.getEventRelativeTo(control.getParentComponent()).position;
    before = control.value();
    gesture = Gesture::pressed;
    escape.pressed();
}

void ValueSlider::VerticalTrack::showAt(juce::Component& page, juce::Point<float> point, float fraction)
{
    // Shorten the track near an edge. Sliding it away from the edge would move the thumb off the press.
    constexpr float margin = 12;
    length = travel;
    if (fraction < 1)
        length = std::min(length, (point.y - margin) / (1 - fraction));
    if (fraction > 0)
        length = std::min(length, (static_cast<float>(page.getHeight()) - margin - point.y) / fraction);
    length = std::max(1.0f, length);
    bottom = point.translated(0, fraction * length);
    const juce::Rectangle<float> bounds{bottom.x - 16, bottom.y - length - margin, 84, length + 2 * margin};
    setBounds(bounds.getSmallestIntegerContainer());
    bottom -= getPosition().toFloat();
    setInterceptsMouseClicks(false, false);
    page.addAndMakeVisible(*this);
}

void ValueSlider::VerticalTrack::paint(juce::Graphics& g)
{
    const auto x = bottom.x;
    const auto top = bottom.y - length;
    const auto y = bottom.y - amount;
    const juce::Rectangle<float> panel{x - 16, top - inset, 32, length + 2 * inset};
    g.setColour(look::colour::panel);
    g.fillRoundedRectangle(panel, 6);
    g.setColour(look::colour::outline);
    g.drawRoundedRectangle(panel.reduced(0.5f), 6, 1);
    g.setColour(look::colour::page);
    g.fillRoundedRectangle(x - 6, top, 12, length, 3);
    g.setColour(look::colour::active);
    g.fillRoundedRectangle(x - 6, y, 12, amount, 3);
    g.setColour(look::colour::text);
    g.fillRoundedRectangle(x - 10, y - 5, 20, 10, 2);
    const juce::Rectangle<float> label{x + 18, y - 11, 50, 22};
    g.setColour(look::colour::page);
    g.fillRoundedRectangle(label, 4);
    g.setColour(look::colour::text);
    g.setFont(look::font::readout());
    g.drawText(value, label, juce::Justification::centred);
}

void ValueSlider::mouseDrag(const juce::MouseEvent& event)
{
    if (finger != event.source)
        return;
    auto* bar = control.getParentComponent();
    const auto delta = event.getEventRelativeTo(bar).position - press;
    const auto fraction = [this](int value) {
        return static_cast<float>(control.slider.valueToProportionOfLength(value));
    };
    if (gesture == Gesture::pressed) {
        if (std::max(std::abs(delta.x), std::abs(delta.y)) < 3)
            return;
        gesture = std::abs(delta.y) > std::abs(delta.x) ? Gesture::vertical : Gesture::horizontal;
        control.slider.onDragStart();
        if (gesture == Gesture::horizontal) {
            row.open(&control, juce::roundToInt(press.x) - position(before));
        } else {
            auto* page = bar->getParentComponent() ? bar->getParentComponent() : bar;
            track.showAt(*page, page->getLocalPoint(bar, press), fraction(before));
        }
    }
    const auto distance = gesture == Gesture::vertical ? -delta.y : delta.x;
    const auto length = gesture == Gesture::vertical ? track.length : travel;
    const int range = control.range.highest - control.range.lowest;
    control.change(before + juce::roundToInt(static_cast<double>(distance) * range / length));
    if (gesture == Gesture::vertical) {
        track.amount = fraction(control.value()) * track.length;
        track.value = readout();
        track.repaint();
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
    row.pressedValue = nullptr;
    const auto last = std::exchange(gesture, Gesture::idle);
    if (last == Gesture::vertical) {
        track.getParentComponent()->removeChildComponent(&track);
        control.slider.onDragEnd();
    } else if (last == Gesture::horizontal) {
        control.slider.onDragEnd();
        row.open(nullptr);
    }
}

void ValueSlider::cancel()
{
    if (gesture == Gesture::horizontal || gesture == Gesture::vertical)
        control.slider.onTakeBack(before);
    finish();
}

} // namespace iconsequence
