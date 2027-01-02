#include "ValueSlider.h"
#include "NumberControl.h"

namespace iconsequence {

namespace {
constexpr int travel = 134, inset = 10;
constexpr int sliderGap = 4;

void distribute(const std::vector<juce::Component*>& parts, int first, int count, juce::Rectangle<int> area)
{
    const auto edge = [&](int i) { return area.getX() + (area.getWidth() + sliderGap) * i / count; };
    for (int i = 0; i < count; ++i)
        parts[first + i]->setBounds(edge(i), area.getY(), edge(i + 1) - edge(i) - sliderGap, area.getHeight());
}

void paintTrack(juce::Graphics& g, float x, float top, float bottom, float y, juce::Colour fill, juce::Colour thumb)
{
    g.setColour(juce::Colour{0xff08090b});
    g.fillRoundedRectangle(x - 6, top, 12, bottom - top, 3);
    g.setColour(fill);
    g.fillRoundedRectangle(x - 6, y, 12, bottom - y, 3);
    g.setColour(thumb);
    g.fillRoundedRectangle(x - 10, y - 5, 20, 10, 2);
}
} // namespace

void ValueSliderRow::place(juce::Rectangle<int> bounds, std::vector<juce::Component*> buttons)
{
    for (auto* previous : parts)
        if (auto* value = dynamic_cast<NumberControl*>(previous);
            value && std::ranges::find(buttons, value) == buttons.end())
            value->footer->finish();
    std::erase_if(buttons, [](auto* part) { return !part->isVisible(); });
    if (active && std::ranges::find(buttons, active) == buttons.end())
        open(nullptr);
    parts = std::move(buttons);
    const int count = static_cast<int>(parts.size());
    const int fixed = playbackArea.isEmpty() ? 0 : 4;
    distribute(parts, 0, count - fixed, bounds);
    distribute(parts, count - fixed, fixed, playbackArea);
    for (auto* part : parts) {
        if (auto* value = dynamic_cast<NumberControl*>(part)) {
            if (!value->footer) {
                value->footer = std::make_unique<ValueSlider>(*this, *value);
                value->addAndMakeVisible(*value->footer);
            }
            value->footer->refresh();
        }
    }
}

void ValueSliderRow::open(NumberControl* next)
{
    if (active == next || (active && active->heldSlider()))
        return;
    auto* previous = std::exchange(active, next);
    if (previous)
        previous->footer->refresh();
    if (active)
        active->footer->refresh();
}

ValueSlider::ValueSlider(ValueSliderRow& owner, NumberControl& value)
    : ToolButton("", value.getName().upToFirstOccurrenceOf(" %", false, false), value.getName(), value.tooltip),
      row(owner),
      control(value),
      up("+", "", value.getName() + " up"),
      down(minusSign(), "", value.getName() + " down")
{
    onClick = [this] {
        if (!row.pressedValue)
            row.open(expanded() ? nullptr : &control);
    };
    editor.setMouseClickGrabsKeyboardFocus(false);
    addChildComponent(editor);
    control.slider.setSliderStyle(juce::Slider::LinearVertical);
    editor.addAndMakeVisible(control.slider);
    control.number.setFont(look::font::readout());
    editor.addAndMakeVisible(control.number);
    for (auto* step : {&up, &down}) {
        const int delta = step == &up ? 1 : -1;
        step->setMargins({});
        step->setRepeatSpeed(400, 60);
        step->onClick = [this, delta] {
            control.endRunOfWheel();
            control.change(control.value() + delta);
        };
        editor.addAndMakeVisible(step);
    }
}

void ValueSlider::refresh()
{
    setBounds(control.getLocalBounds());

    const auto enable = [](ToolButton& step, bool available) {
        if (!available && step.hasKeyboardFocus(false))
            step.giveAwayKeyboardFocus();
        step.setEnabled(available);
    };
    enable(up, control.value() < control.range.highest);
    enable(down, control.value() > control.range.lowest);
    if (editor.isEnabled() != isEnabled()) {
        editor.setEnabled(isEnabled());
        if (expanded()) {
            if (isEnabled())
                editor.escape.pressed();
            else
                editor.escape.released();
        }
    }
    if (expanded()) {
        auto& host = page();
        const auto anchor = host.getLocalArea(this, getLocalBounds());
        constexpr int width = 128, height = 272;
        editor.setBounds(juce::Rectangle<int>{anchor.getCentreX() - width / 2, anchor.getBottom() + 4, width, height}
                             .constrainedWithin(host.getLocalBounds()));
        down.setBounds(6, 28, 32, 32);
        up.setBounds(90, 28, 32, 32);
        control.number.setBounds(40, 28, 48, 32);
        control.slider.setBounds(6, 66, width - 12, height - 74);
        if (!editor.isVisible()) {
            host.addAndMakeVisible(editor);
            host.addMouseListener(&editor, true);
            editor.escape.pressed();
        }
    } else {
        if (editor.isVisible()) {
            editor.getParentComponent()->removeMouseListener(&editor);
            editor.escape.released();
            editor.setVisible(false);
            addChildComponent(editor);
        }
        editor.setBounds(getLocalBounds());
    }
    repaint();
}

juce::Component& ValueSlider::page() const
{
    auto* bar = control.getParentComponent();
    return bar->getParentComponent() ? *bar->getParentComponent() : *bar;
}

ValueSlider::Editor::~Editor()
{
    if (auto* host = getParentComponent())
        host->removeMouseListener(this);
}

void ValueSlider::Editor::focusOfChildComponentChanged(FocusChangeType)
{
    // A panel or question opened from the keyboard can take focus without an outside click.
    if (owner.expanded() && !hasKeyboardFocus(true) && getCurrentlyFocusedComponent() && !owner.hasKeyboardFocus(true))
        owner.row.open(nullptr);
}

void ValueSlider::Editor::mouseDown(const juce::MouseEvent& event)
{
    auto* target = event.originalComponent;
    if (target != this && !isParentOf(target) && target != &owner)
        owner.row.open(nullptr);
}

void ValueSlider::Editor::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    // The page also sends us wheel events as an outside-click listener.
    if (event.eventComponent == this)
        owner.control.mouseWheelMove(event, wheel);
}

void ValueSlider::Editor::paint(juce::Graphics& g)
{
    const auto panel = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(look::colour::panel);
    g.fillRoundedRectangle(panel, 6);
    g.setColour(look::colour::outline);
    g.drawRoundedRectangle(panel, 6, 1);
    g.setColour(look::colour::text);
    g.setFont(look::font::label().boldened());
    g.drawText(owner.getButtonText(), 0, 2, getWidth(), 24, juce::Justification::centred);
}

void NumberControl::NumberSlider::paint(juce::Graphics& g)
{
    if (!isVertical())
        return EscapableSlider::paint(g);
    paintTrack(g, static_cast<float>(getWidth()) / 2, getPositionOfValue(getMaximum()),
               getPositionOfValue(getMinimum()), getPositionOfValue(getValue()), findColour(trackColourId),
               findColour(thumbColourId));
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
    g.setFont(look::font::label());
    g.drawFittedText(getButtonText(), label.removeFromBottom(14), juce::Justification::centred, 1);
    g.setFont(look::font::readout());
    g.drawFittedText(value, label, juce::Justification::centred, 1);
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
    paintTrack(g, x, top, bottom.y, y, look::colour::active, look::colour::text);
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
        row.open(nullptr);
        control.slider.onDragStart();
        track.showAt(page(), page().getLocalPoint(bar, press), fraction(before));
    }
    const auto distance = gesture == Gesture::vertical ? -delta.y : delta.x;
    const auto length = gesture == Gesture::vertical ? track.length : travel;
    const int range = control.range.highest - control.range.lowest;
    control.change(before + juce::roundToInt(static_cast<double>(distance) * range / length));
    track.amount = fraction(control.value()) * track.length;
    track.value = readout();
    track.repaint();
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
    if (last == Gesture::vertical || last == Gesture::horizontal) {
        track.getParentComponent()->removeChildComponent(&track);
        control.slider.onDragEnd();
    }
}

void ValueSlider::dismiss()
{
    control.number.hideEditor(true);
    row.open(nullptr);
}

void ValueSlider::cancel()
{
    if (gesture == Gesture::horizontal || gesture == Gesture::vertical)
        control.slider.onTakeBack(before);
    finish();
}

} // namespace iconsequence
