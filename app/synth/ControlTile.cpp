#include "ControlTile.h"
#include "ToText.h"
#include "ValueText.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

namespace {
constexpr int tileMargin = 6;
constexpr int tileNameHeight = 15;
constexpr int tileValueHeight = 21;
constexpr float barHeight = 4.0f;
constexpr float segmentGap = 2.0f;
constexpr int mostSegments = 16; // More steps than this look like a solid bar, so they are drawn as one.

constexpr float smallestDrag = 4.0f; // Less than this is a tap with an unsteady finger.
constexpr double unitsForSmoothRange = 220;
constexpr double mostUnitsForOneStep = 24;
constexpr double fewestUnitsForOneStep = 5;

// Shorter than the time that most systems allow for a double click, so that a tap still feels quick. A second
// press can come when the field or the list is open already.
constexpr int millisecondsUntilTapCounts = 280;
} // namespace

class ControlTile::NumberField final : public TextField {
public:
    explicit NumberField(ControlTile& owner) : TextField(owner.getTitle()), tile(owner) {}

    void mouseDown(const juce::MouseEvent& event) override
    {
        if (tile.takeSecondPress(event))
            return; // This field is deleted by now.
        TextField::mouseDown(event);
    }

private:
    ControlTile& tile;
};

ControlTile::ControlTile(OpenInstrument& openInstrument, const ControlInfo& control)
    : instrument(openInstrument), info(control), turn(openInstrument, control)
{
    setTitle(toText(info.group) + " " + toText(info.name));
    setDescription(toText(info.explanation));
    setWantsKeyboardFocus(true);
    setRepaintsOnMouseActivity(true);
    setMouseCursor(juce::MouseCursor::UpDownLeftRightResizeCursor);
    refresh();
}

ControlTile::~ControlTile()
{
    stopTyping(false);
}

void ControlTile::refresh()
{
    setEnabled(!instrument.isEmptySlot());
    const Shown now{shownValue(), instrument.value(info), instrument.presetValue(info)};
    if (shown == now)
        return;
    shown = now;

    const auto toSet = info.choices.empty() ? "Drag to change, tap to type." : "Drag to change, tap to choose.";
    setTooltip(toText(info.explanation) + "\n" + toSet + " Double-tap for the preset's " +
               valueText(info, now.fromPreset) + ".");
    if (auto* handler = getAccessibilityHandler())
        handler->notifyAccessibilityEvent(juce::AccessibilityEvent::valueChanged);
    repaint();
}

void ControlTile::letGo()
{
    stopTimer();
    drag.reset();
    turn.end();
    stopTyping(true);
}

// Input

void ControlTile::mouseDown(const juce::MouseEvent& event)
{
    const auto otherFingerIsDown = drag && drag->finger != event.source && drag->finger.isDragging();
    if (otherFingerIsDown || !event.mods.isLeftButtonDown())
        return;
    letGo(); // In case the last release never arrived.
    if (const auto sound = instrument.soundHere())
        drag = Drag{event.source, event.position, *sound, isSecondPress(event.eventTime)};
}

void ControlTile::mouseDrag(const juce::MouseEvent& event)
{
    if (!drag || drag->finger != event.source)
        return;
    if (!instrument.isStillOn(drag->sound)) {
        letGo();
        return;
    }
    const auto movement = event.position - drag->last;
    if (!drag->hasMoved && movement.getDistanceFromOrigin() < smallestDrag)
        return;
    drag->hasMoved = true;
    drag->last = event.position;
    turn.moveBy((movement.x - movement.y) / unitsForWholeRange());
    refresh();
}

void ControlTile::mouseUp(const juce::MouseEvent& event)
{
    if (!drag || drag->finger != event.source)
        return;
    mouseDrag(event); // The last movement can arrive with the release only.
    if (!drag)
        return; // Another sound is open by now.
    const auto released = *std::exchange(drag, std::nullopt);
    turn.end();
    lastTap.reset();
    if (released.hasMoved)
        return;

    lastTap = Tap{event.mouseDownTime, released.sound}; // After a second press as well, for a third one.
    if (released.isSecondPress)
        backToPreset();
    else if (info.choices.size() == 2)
        tap(); // Switching needs no waiting: a second tap still ends at the preset's value.
    else
        startTimer(millisecondsUntilTapCounts);
}

void ControlTile::timerCallback()
{
    stopTimer();
    if (lastTap && instrument.isStillOn(lastTap->sound))
        tap();
}

// JUCE counts presses too, but also those on something else that was here a moment ago.
bool ControlTile::isSecondPress(juce::Time pressed) const
{
    const auto doubleClickTime = juce::RelativeTime::milliseconds(juce::MouseEvent::getDoubleClickTimeout());
    return lastTap && instrument.isStillOn(lastTap->sound) && pressed > lastTap->pressed &&
           pressed - lastTap->pressed <= doubleClickTime;
}

// JUCE does not send on a press that closes the list.
bool ControlTile::wasListClosedBySecondPress() const
{
    const auto mouse = juce::Desktop::getInstance().getMainMouseSource();
    return isSecondPress(mouse.getLastMouseDownTime()) &&
           getLocalBounds().toFloat().contains(getLocalPoint(nullptr, mouse.getLastMouseDownPosition()));
}

// For a press on the open field.
bool ControlTile::takeSecondPress(const juce::MouseEvent& event)
{
    if (!event.mods.isLeftButtonDown() || !isSecondPress(event.eventTime))
        return false;
    lastTap->pressed = event.eventTime;
    stopTyping(false);
    backToPreset();
    return true;
}

void ControlTile::tap()
{
    if (info.choices.empty()) {
        startTyping();
    } else if (info.choices.size() == 2) {
        instrument.set(info, instrument.value(info) == info.lowest ? info.highest : info.lowest);
        refresh();
    } else {
        openChoices();
    }
}

void ControlTile::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    if (drag || isTyping())
        return;
    turn.turnWheel(wheel);
    refresh();
}

bool ControlTile::keyPressed(const juce::KeyPress& key)
{
    if (turn.pressKey(key)) {
        refresh();
        return true;
    }
    const auto letter = key.getTextCharacter();
    const auto isNumber = juce::CharacterFunctions::isDigit(letter) || letter == '-' || letter == '.';
    if (isNumber && info.choices.empty()) {
        startTyping(juce::String::charToString(letter));
        return true;
    }
    if (key == juce::KeyPress::returnKey) {
        tap();
        return true;
    }
    return false;
}

void ControlTile::backToPreset()
{
    instrument.set(info, instrument.presetValue(info));
    refresh();
}

juce::String ControlTile::shownValue() const
{
    return instrument.isReadable(info) ? valueText(info, instrument.value(info)) : juce::String{};
}

double ControlTile::unitsForWholeRange() const
{
    const auto step = turn.stepDistance();
    if (step <= 0)
        return unitsForSmoothRange;
    return std::clamp(unitsForSmoothRange * step, fewestUnitsForOneStep, mostUnitsForOneStep) / step;
}

// Typing and choosing

void ControlTile::startTyping(const juce::String& firstLetters)
{
    if (!info.choices.empty())
        return;
    const auto sound = instrument.soundHere();
    if (!sound)
        return;
    letGo();
    typingSound = sound;
    editor = std::make_unique<NumberField>(*this);
    editor->setJustification(juce::Justification::centred);
    editor->setKeyboardType(info.lowest < 0 ? juce::TextInputTarget::textKeyboard // Has a minus.
                                            : juce::TextInputTarget::decimalKeyboard);
    editor->setText(firstLetters.isEmpty() ? shownValue() : firstLetters, false);
    editor->addListener(this);
    addAndMakeVisible(*editor);
    resized();
    if (isShowing())
        editor->grabKeyboardFocus();
    if (firstLetters.isEmpty())
        editor->selectAll();
    else
        editor->moveCaretToEnd();
}

void ControlTile::stopTyping(bool keepValue)
{
    // Moved out first, because removing the editor takes the focus from it and leads back here.
    const auto sound = std::exchange(typingSound, std::nullopt);
    const auto closing = std::exchange(editor, nullptr);
    if (closing == nullptr)
        return;
    const auto hadFocus = closing->hasKeyboardFocus(true);
    // What is shown is rounded, so text that nobody changed must not change the value.
    const auto text = closing->getText();
    if (keepValue && instrument.isStillOn(sound)) {
        if (const auto typed = valueFromText(info, text, instrument.value(info)); typed && text != shownValue())
            instrument.set(info, *typed);
    }
    closing->removeListener(this);
    removeChildComponent(closing.get());
    if (hadFocus && isShowing())
        grabKeyboardFocus();
    refresh();
}

void ControlTile::openChoices()
{
    juce::PopupMenu menu;
    const auto isKnown = instrument.isReadable(info);
    const auto chosen = instrument.value(info);
    for (size_t choice = 0; choice < info.choices.size(); ++choice) {
        const auto value = static_cast<double>(choice);
        menu.addItem(static_cast<int>(choice) + 1, valueText(info, value), true, isKnown && value == chosen);
    }
    const auto options =
        juce::PopupMenu::Options{}.withTargetComponent(this).withStandardItemHeight(look::size::touchTarget);
    menu.showMenuAsync(options, [tile = SafePointer<ControlTile>{this}, sound = instrument.soundHere()](int item) {
        if (tile == nullptr || !tile->instrument.isStillOn(sound))
            return;
        if (item > 0) {
            tile->instrument.set(tile->info, item - 1);
            tile->refresh();
        } else if (tile->wasListClosedBySecondPress()) {
            tile->backToPreset();
        }
    });
}

// Drawing

void ControlTile::resized()
{
    if (editor != nullptr)
        editor->setBounds(valueBounds().expanded(tileMargin - 2, 3));
}

juce::Rectangle<int> ControlTile::valueBounds() const
{
    const auto area = getLocalBounds().reduced(tileMargin - 2, tileMargin).withTrimmedTop(tileNameHeight);
    return area.withTrimmedBottom(static_cast<int>(barHeight)).withSizeKeepingCentre(area.getWidth(), tileValueHeight);
}

void ControlTile::paint(juce::Graphics& g)
{
    const auto hasFocus = hasKeyboardFocus(true);
    const auto thickness = hasFocus ? look::size::focusRing : look::size::outline;
    const auto shape = getLocalBounds().toFloat().reduced(thickness / 2);
    const auto isHovered = isEnabled() && (isMouseOver(true) || drag);
    g.setOpacity(isEnabled() ? 1.0f : 0.5f);
    g.setColour(look::colour::control.interpolatedWith(look::colour::text, isHovered ? 0.1f : 0.0f));
    g.fillRoundedRectangle(shape, look::size::corner);
    if (hasFocus) {
        g.setColour(look::colour::focus);
        g.drawRoundedRectangle(shape, look::size::corner, thickness);
    }

    auto area = getLocalBounds().reduced(tileMargin - 2, tileMargin);
    const auto bar = area.removeFromBottom(static_cast<int>(barHeight)).toFloat();
    if (instrument.isReadable(info))
        drawBar(g, bar);
    g.setColour(look::colour::textQuiet);
    g.setFont(look::font::label());
    g.drawFittedText(toText(info.name), area.removeFromTop(tileNameHeight), juce::Justification::centred, 1);
    if (isTyping())
        return;
    g.setColour(look::colour::text);
    g.setFont(look::font::body());
    g.drawFittedText(shownValue(), valueBounds(), juce::Justification::centred, 1);
}

// A row of steps where there are few, and otherwise a bar. The bar grows from zero, wherever that is. A
// notch marks the preset's value, once the control is somewhere else.
void ControlTile::drawBar(juce::Graphics& g, juce::Rectangle<float> area) const
{
    const auto position = static_cast<float>(positionOf(info, instrument.value(info)));
    const auto steps = turn.stepDistance() > 0 ? juce::roundToInt(1 / turn.stepDistance()) + 1 : 0;
    if (steps > 0 && steps <= mostSegments) {
        const auto width = (area.getWidth() - segmentGap * static_cast<float>(steps - 1)) / static_cast<float>(steps);
        const auto chosen = juce::roundToInt(position * static_cast<float>(steps - 1));
        for (int step = 0; step < steps; ++step) {
            g.setColour(step == chosen ? look::colour::active : look::colour::page);
            g.fillRect(area.getX() + static_cast<float>(step) * (width + segmentGap), area.getY(), width,
                       area.getHeight());
        }
        return;
    }

    g.setColour(look::colour::page);
    g.fillRoundedRectangle(area, barHeight / 2);
    const auto zero = info.lowest < 0 ? static_cast<float>(positionOf(info, 0)) : 0.0f;
    const auto [left, right] = std::minmax(zero, position);
    g.setColour(look::colour::active);
    g.fillRoundedRectangle(area.withX(area.getX() + left * area.getWidth()).withWidth((right - left) * area.getWidth()),
                           barHeight / 2);
    const auto presetPosition = static_cast<float>(positionOf(info, instrument.presetValue(info)));
    if (std::abs(presetPosition - position) > 0.005f) {
        g.setColour(look::colour::text);
        g.fillRect(juce::Rectangle<float>{2.0f, area.getHeight() + 4.0f}.withCentre(
            {area.getX() + presetPosition * area.getWidth(), area.getCentreY()}));
    }
}

// Screen readers hear the value as text, and can step through it or set it by name or number.
std::unique_ptr<juce::AccessibilityHandler> ControlTile::createAccessibilityHandler()
{
    class Value final : public juce::AccessibilityValueInterface {
    public:
        explicit Value(ControlTile& owner) : tile(owner) {}

        bool isReadOnly() const override { return false; }
        double getCurrentValue() const override { return tile.instrument.value(tile.info); }
        juce::String getCurrentValueAsString() const override { return tile.shownValue(); }
        void setValue(double value) override
        {
            tile.instrument.set(tile.info, std::clamp(value, tile.info.lowest, tile.info.highest));
            tile.refresh();
        }
        void setValueAsString(const juce::String& text) override
        {
            for (size_t choice = 0; choice < tile.info.choices.size(); ++choice)
                if (text.equalsIgnoreCase(toText(tile.info.choices[choice].name)))
                    return setValue(static_cast<double>(choice));
            if (const auto value = valueFromText(tile.info, text, getCurrentValue()))
                setValue(*value);
        }
        AccessibleValueRange getRange() const override
        {
            const auto step = tile.turn.stepDistance() > 0 ? 1.0 : (tile.info.highest - tile.info.lowest) / 100;
            return {{tile.info.lowest, tile.info.highest}, step};
        }

    private:
        ControlTile& tile;
    };

    const auto actions =
        juce::AccessibilityActions{}.addAction(juce::AccessibilityActionType::press, [this] { tap(); });
    return std::make_unique<juce::AccessibilityHandler>(
        *this, juce::AccessibilityRole::slider, actions,
        juce::AccessibilityHandler::Interfaces{std::make_unique<Value>(*this)});
}

} // namespace iconsequence
