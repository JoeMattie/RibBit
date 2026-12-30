#include "ListScreen.h"

namespace iconsequence::mixer {

ListScreen::ListScreen(const juce::String& name, const Range& range, std::function<juce::String(int)> textOf,
                       std::shared_ptr<const PedalDesign> designToUse, size_t placeOnPedal)
    : SliderBox(name, range, std::move(textOf)), design(std::move(designToUse)), place(placeOnPedal)
{
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

// It stays as bright as before, because it is no control that waits for something.
void ListScreen::enablementChanged()
{
    MixerSlider::enablementChanged();
    setMouseCursor(isEnabled() ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void ListScreen::showEffectOn(bool isOn)
{
    if (std::exchange(isEffectOn, isOn) != isOn)
        repaint();
}

void ListScreen::forgetInput()
{
    endDrag();
    if (std::exchange(isListOpen, false))
        juce::PopupMenu::dismissAllActiveMenus(); // Only one can be open at a time.
}

ListScreen::Part ListScreen::partAt(juce::Point<float> point) const
{
    const auto onPedal = point.toInt() + screen().field.getPosition();
    if (!isEnabled() || !screen().field.contains(onPedal))
        return Part::none;
    if (screen().back && screen().back->field.contains(onPedal))
        return Part::back;
    if (screen().next && screen().next->field.contains(onPedal))
        return Part::next;
    return Part::glass;
}

void ListScreen::pointAt(Part part)
{
    if (std::exchange(pointedAt, part) != part)
        repaint();
}

void ListScreen::mouseMove(const juce::MouseEvent& event)
{
    pointAt(partAt(event.position));
}

void ListScreen::mouseExit(const juce::MouseEvent& event)
{
    SliderBox::mouseExit(event);
    pointAt(Part::none);
}

void ListScreen::mouseDown(const juce::MouseEvent& event)
{
    if (isPressFromOther(event))
        return;
    SliderBox::mouseDown(event); // Whatever ends a drag of a slider also makes the release count for nothing.
    held = rightClick.hasUsedPress() || event.mods.isPopupMenu() ? Part::none : partAt(event.position);
    pointAt(held);
    repaint();
}

void ListScreen::mouseDrag(const juce::MouseEvent& event)
{
    if (!isFromOther(event))
        pointAt(partAt(event.position));
}

void ListScreen::mouseUp(const juce::MouseEvent& event)
{
    if (isFromOther(event))
        return;
    const auto pressed = std::exchange(held, Part::none);
    const bool isClick = pressed != Part::none && pressed == partAt(event.position) && !hasDragEnded();
    if (isClick && pressed != Part::glass)
        step(pressed == Part::next ? 1 : -1); // While it is held, so that this is one step to undo.
    SliderBox::mouseUp(event);
    repaint();
    if (isClick && pressed == Part::glass)
        openList();
}

// It is no slider for the eye, so the wheel slides the shelf, as over a button.
void ListScreen::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    juce::Component::mouseWheelMove(event, wheel);
}

void ListScreen::step(int way)
{
    const int first = juce::roundToInt(getMinimum()), count = juce::roundToInt(getMaximum()) - first + 1;
    setValue(first + (amount() - first + way + count) % count, juce::sendNotificationSync);
}

void ListScreen::openList()
{
    juce::PopupMenu menu;
    const int first = juce::roundToInt(getMinimum());
    for (int each = first; each <= juce::roundToInt(getMaximum()); ++each)
        menu.addItem(each - first + 1, getTextFromValue(each), true, each == amount());
    isListOpen = true;
    menu.showMenuAsync(
        juce::PopupMenu::Options{}.withTargetComponent(*this).withStandardItemHeight(look::size::touchTarget),
        [list = SafePointer{this}, first](int item) {
            if (list != nullptr && std::exchange(list->isListOpen, false) && item != 0)
                list->choose(first + item - 1);
        });
}

void ListScreen::choose(int chosen)
{
    beforeMove();
    if (chosen == amount())
        return onSetAgain();
    const ScopedDragNotification asOneStep{*this};
    setValue(chosen, juce::sendNotificationSync);
}

void ListScreen::paint(juce::Graphics& g)
{
    {
        const juce::Graphics::ScopedSaveState inField{g};
        g.setOrigin(-screen().field.getPosition()); // From here on, places are those on the pedal.
        if (screen().back)
            paintButton(g, *screen().back, Part::back);
        if (screen().next)
            paintButton(g, *screen().next, Part::next);
        screen().paintName(g, getTextFromValue(getValue()), isEffectOn);
        if (pointedAt == Part::glass) {
            g.setColour(juce::Colours::white.withAlpha(held == Part::glass ? 0.2f : 0.1f)); // As on every glass.
            if (screen().glassCorner > 0)
                g.fillRoundedRectangle(screen().glass.toFloat(), screen().glassCorner);
            else
                g.fillRect(screen().glass);
        }
    }
    drawEdgesOnPedal(g, getLocalBounds(), {.hasKeyboard = hasKeyboardFocus(false), .isInNote = isInNote()});
}

void ListScreen::paintButton(juce::Graphics& g, const PedalDesign::ListScreen::Button& button, Part part) const
{
    const bool isPointedAt = pointedAt == part, isPressed = isPointedAt && held == part;
    (isPressed ? button.pressed : button.up).draw(g, button.corner);
    if (isPointedAt)
        drawTouched(g, design->letters, button.field, isPressed);
}

} // namespace iconsequence::mixer
