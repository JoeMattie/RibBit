#include "ControlTile.h"
#include "ControlLayout.h"
#include "InstrumentKnobs.h"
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
constexpr int mostSegments = 21; // More steps than this look like a solid bar, so they are drawn as one.

constexpr float smallestDrag = 4.0f; // Less than this is a tap with an unsteady finger.
constexpr double unitsForSmoothRange = 220;
constexpr double mostUnitsForOneStep = 24;
constexpr double fewestUnitsForOneStep = 5;

// Shorter than the time that most systems allow for a double click, so that a tap still feels quick.
constexpr int millisecondsUntilTapCounts = 280;

// Every press in the app, by mouse or finger and wherever it was.
int pressesSoFar()
{
    return juce::Desktop::getInstance().getMouseButtonClickCounter();
}
} // namespace

// Opens before a slow double click is over. Then its second click lands in here, and counts for the control.
class ControlTile::NumberField final : public TextField {
public:
    explicit NumberField(ControlTile& owner) : TextField(owner.getTitle()), tile(owner) {}

    bool keyPressed(const juce::KeyPress& key) override
    {
        tile.lastTap.reset();
        return TextField::keyPressed(key);
    }

    void insertTextAtCaret(const juce::String& text) override
    {
        tile.lastTap.reset();
        tile.hasTyped = true;
        TextField::insertTextAtCaret(text);
    }

    // JUCE calls this on the release, within the double-click time of the system, and never after a drag.
    void mouseDoubleClick(const juce::MouseEvent& event) override
    {
        if (tile.followsTap(pressesSoFar()) && event.getDistanceFromDragStart() < static_cast<int>(smallestDrag))
            tile.endDoubleTapInField(); // Deletes this field.
        else
            TextField::mouseDoubleClick(event);
    }

private:
    ControlTile& tile;
};

ControlTile::ControlTile(OpenInstrument& openInstrument, const ControlInfo& control)
    : instrument(openInstrument), info(control), turn(openInstrument, control)
{
    setDescription(toText(info.explanation));
    setWantsKeyboardFocus(true);
    setRepaintsOnMouseActivity(true);
    setMouseCursor(juce::MouseCursor::UpDownLeftRightResizeCursor);
    refresh();
}

ControlTile::~ControlTile()
{
    onLetGo = [] {}; // Nothing is left that could change.
    stopTyping(false);
}

void ControlTile::refresh()
{
    if (instrument.showsHeldKeys(info))
        stopTyping(false); // The number would be for something that the box does not show any more.
    const auto wasEnabled = isEnabled();
    const auto canChange = instrument.canChange(info);
    setEnabled(canChange || (wasEnabled && isHeld()));
    if (canChange)
        historySeen = instrument.historySteps();
    if (wasEnabled && !isEnabled()) {
        stopTyping(false);
        letGo();
    }
    showNow(getAccessibilityHandler());
}

void ControlTile::followHeard()
{
    if (isEnabled() != instrument.canChange(info))
        refresh();
    else if (!shown || shown->value != instrument.value(info))
        showNow(nullptr);
}

void ControlTile::handIsOff()
{
    refresh();
    onLetGo();
}

bool ControlTile::isGone() const
{
    return historySeen != instrument.historySteps() && !(instrument.isShown(info) && instrument.canChange(info));
}

void ControlTile::showNow(juce::AccessibilityHandler* handler)
{
    const auto isOfHeldKeys = instrument.showsHeldKeys(info);
    const Shown now{instrument.text(info),
                    instrument.value(info),
                    instrument.presetValue(info),
                    instrument.isInNote(info) && !isOfHeldKeys,
                    instrument.showsArpNote(info) ? instrument.arpNoteName() : juce::String{},
                    isOfHeldKeys};
    if (shown == now)
        return;
    shown = now;
    describe(now);
    if (handler != nullptr)
        handler->notifyAccessibilityEvent(juce::AccessibilityEvent::valueChanged);
    repaint();
}

// See OpenInstrument::takeOutOfNote().
juce::String ControlTile::howToTakeOut() const
{
    const auto switched = instrument.switchedBy(info);
    if (switched.empty())
        return howToTakeOutOfNote;
    return howToTakeOutOfNote + (" A " + toText(switched.front()->name)) + " that only counts with it goes too.";
}

void ControlTile::describe(const Shown& now)
{
    const auto name = toText(info.group) + " " + toText(info.name);
    const auto toSet = info.choices.empty() ? "Drag to change, tap to type." : "Drag to change, tap to choose.";
    if (now.arpNote.isEmpty()) {
        setTitle(name);
        setTooltip(toText(info.explanation) + "\n" + toSet + " Double-tap for the preset's " +
                   valueText(info, now.fromPreset) + "." + (now.isInNote ? howToTakeOut() : juce::String{}));
    } else {
        setTitle(name + " of " + now.arpNote);
        if (now.isOfHeldKeys)
            return setTooltip("One of the keys that you hold, in semitones from the lowest.");
        setTooltip("A pitch of the selected note, in semitones from its key.\n" + juce::String{toSet} +
                   " The sound stays as it is.");
    }
}

void ControlTile::enablementChanged()
{
    setAlpha(isEnabled() ? 1.0f : 0.5f);
}

void ControlTile::letGo()
{
    stopTimer();
    const auto wasDragged = std::exchange(drag, std::nullopt).has_value();
    tapSound.reset();
    turn.end();
    stopTyping(true);
    if (wasDragged)
        handIsOff();
}

// Input

void ControlTile::mouseDown(const juce::MouseEvent& event)
{
    if (instrument.knobs().choosing()) {
        if (event.mods.isLeftButtonDown())
            instrument.knobs().select(info);
        return;
    }
    const auto otherFingerIsDown = drag && drag->finger != event.source && drag->finger.isDragging();
    if (otherFingerIsDown || rightClick.uses(event) || !isEnabled() || !event.mods.isLeftButtonDown())
        return;
    letGo(); // In case the last release never arrived.
    if (!isEnabled())
        return;
    escape.pressed();
    if (const auto sound = instrument.controlHere(info))
        drag = Drag{event.source, event.position, false, sound, pressesSoFar(), instrument.keepStill(info)};
}

void ControlTile::mouseDrag(const juce::MouseEvent& event)
{
    if (!drag || drag->finger != event.source)
        return;
    if (!instrument.isStillOn(drag->sound) || isGone()) {
        letGo();
        return;
    }
    const auto movement = event.position - drag->last;
    if (!drag->hasMoved && movement.getDistanceFromOrigin() < smallestDrag)
        return;
    drag->hasMoved = true;
    drag->last = event.position;
    turn.dragBy((movement.x - movement.y) / unitsForWholeRange());
    refresh();
}

void ControlTile::mouseUp(const juce::MouseEvent& event)
{
    if (!drag || drag->finger == event.source)
        escape.released();
    if (!drag || drag->finger != event.source)
        return;
    mouseDrag(event); // The last movement can arrive with the release only.
    if (!drag)
        return; // Another sound is open by now.
    const auto wasTap = !drag->hasMoved;
    const auto sound = drag->sound;
    const auto press = drag->press;
    const auto isDoubleTap = wasTap && event.getNumberOfClicks() >= 2 && followsTap(press);
    if (!wasTap)
        lastTap.reset();
    else if (isDoubleTap && lastTap->sound == sound)
        lastTap->press = press; // A third one goes back to the same.
    else
        lastTap = Tap{press, sound, instrument.setting(info)};
    drag.reset();
    turn.end();
    handIsOff();
    if (!wasTap || !isEnabled())
        return;

    if (isDoubleTap) {
        stopTimer();
        tapSound.reset();
        instrument.set(info, instrument.presetValue(info), &lastTap->before);
        refresh();
    } else if (info.choices.size() == 2) {
        tap(); // Switching needs no waiting: a second tap still ends at the preset's value.
    } else {
        tapSound = sound;
        startTimer(millisecondsUntilTapCounts);
    }
}

void ControlTile::takeBackDrag()
{
    if (!drag)
        return;
    drag.reset();
    turn.takeBack();
    handIsOff();
    repaint();
}

// Also while the control has no effect, such as Width for Hiss. The note changes it all the same. But not while the box
// shows a chord that somebody holds.
bool ControlTile::takeOutOfNote()
{
    if (!instrument.isInNote(info) || instrument.showsHeldKeys(info))
        return false;
    letGo();
    instrument.takeOutOfNote(info);
    refresh();
    return true;
}

void ControlTile::timerCallback()
{
    stopTimer();
    const auto sound = std::exchange(tapSound, std::nullopt);
    if (instrument.isStillOn(sound))
        tap();
}

// JUCE makes a double click of any two presses that are close in time and place, also when the first one was on
// something else. Here the press right before this one has to be a tap on this control.
bool ControlTile::followsTap(int press) const
{
    return lastTap && press - lastTap->press <= 1;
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

void ControlTile::mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    if (instrument.knobs().choosing() || drag || isTyping() || !isEnabled())
        return;
    turn.turnWheel(wheel, event.mods);
    refresh();
}

bool ControlTile::keyPressed(const juce::KeyPress& key)
{
    lastTap.reset();
    if (instrument.knobs().choosing()) {
        if (key != juce::KeyPress::returnKey && key != juce::KeyPress::spaceKey)
            return false;
        instrument.knobs().select(info);
        return true;
    }
    if (!isEnabled())
        return false;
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
    if (!info.choices.empty() || instrument.showsHeldKeys(info))
        return;
    const auto sound = instrument.controlHere(info);
    if (!sound)
        return;
    letGo();
    if (!isEnabled())
        return; // Only the hand has kept it from going grey.
    typingSound = sound;
    typingHand = instrument.keepStill(info);
    hasTyped = firstLetters.isNotEmpty();
    editor = std::make_unique<NumberField>(*this);
    editor->setJustification(juce::Justification::centred);
    editor->setKeyboardType(info.lowest < 0 ? juce::TextInputTarget::textKeyboard // Has a minus.
                                            : juce::TextInputTarget::decimalKeyboard);
    editor->setText(firstLetters.isEmpty() ? instrument.text(info) : firstLetters, false);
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
    const auto hand = std::exchange(typingHand, nullptr);
    const auto closing = std::exchange(editor, nullptr);
    if (closing == nullptr)
        return;
    const auto hadFocus = closing->hasKeyboardFocus(true);
    // What is shown is rounded, so text that nobody changed must not change the value. The same text typed again counts
    // only when the song has another number than the one that is heard.
    const auto text = closing->getText();
    const auto isAnother = text != instrument.text(info) || (hasTyped && instrument.isOnlyHeard(info));
    if (keepValue && instrument.isStillOn(sound) && !isGone() && isAnother)
        instrument.setText(info, text);
    closing->removeListener(this);
    removeChildComponent(closing.get());
    if (hadFocus && isShowing())
        grabKeyboardFocus();
    handIsOff();
}

void ControlTile::endDoubleTapInField()
{
    const auto isSameSound = instrument.isStillOn(typingSound);
    lastTap->press = pressesSoFar(); // So a third one does not open the field again.
    stopTyping(false);
    if (isSameSound)
        backToPreset();
}

void ControlTile::openChoices()
{
    juce::PopupMenu menu;
    const auto isKnown = instrument.isReadable(info);
    const auto chosen = instrument.value(info);
    for (size_t choice = 0; choice < info.choices.size(); ++choice) {
        const auto value = static_cast<double>(choice);
        menu.addItem(static_cast<int>(choice) + 1, longValueText(info, value), true, isKnown && value == chosen);
    }
    const auto options =
        juce::PopupMenu::Options{}.withTargetComponent(this).withStandardItemHeight(look::size::touchTarget);
    menu.showMenuAsync(options, [tile = SafePointer{this}, began = instrument.controlHere(info)](int item) {
        if (tile != nullptr && item > 0 && tile->instrument.isStillOn(began)) {
            tile->instrument.set(tile->info, item - 1);
            tile->refresh();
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

juce::String ControlTile::getTooltip()
{
    const auto source = instrument.knobs().source(info);
    const auto text = juce::SettableTooltipClient::getTooltip();
    return source.isEmpty() ? text : source + "\n" + text;
}

void ControlTile::paint(juce::Graphics& g)
{
    const auto hasFocus = hasKeyboardFocus(true) || instrument.knobs().selected(info);
    const auto thickness = hasFocus ? look::size::focusRing : look::size::outline;
    const auto shape = getLocalBounds().toFloat().reduced(thickness / 2);
    const auto isHovered = isEnabled() && (isMouseOver(true) || drag);
    g.setColour(look::colour::control.interpolatedWith(look::colour::text, isHovered ? 0.1f : 0.0f));
    g.fillRoundedRectangle(shape, look::size::corner);
    const bool inNote = shown && shown->isInNote;
    if (inNote)
        look::drawInNote(g, getLocalBounds());
    if (hasFocus) {
        g.setColour(look::colour::focus);
        const float inset = inNote ? synthpage::focusInsetInNote : 0;
        g.drawRoundedRectangle(shape.reduced(inset), look::size::corner - inset, thickness);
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
    const auto& knobs = instrument.knobs();
    const auto label = knobs.label(info);
    const auto showKnob = knobs.choosing() && label.isNotEmpty();
    g.drawFittedText(showKnob ? label : instrument.text(info), valueBounds(), juce::Justification::centred, 1);
    if (label.isNotEmpty()) {
        const auto marker = [bar](float position) {
            return juce::Rectangle<float>{8, 8}.withCentre({bar.getX() + position * bar.getWidth(), bar.getCentreY()});
        };
        g.fillEllipse(marker(static_cast<float>(positionOf(info, instrument.value(info)))));
        if (const auto waiting = knobs.waiting(info))
            g.drawEllipse(marker(*waiting), 1.5f);
    }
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
    const auto isOffAtLeft = info.offBelow && isOff(info, instrument.value(info)); // Off is not the lowest pitch.
    const auto [left, right] = std::minmax(zero, isOffAtLeft ? zero : position);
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

        bool isReadOnly() const override
        {
            return tile.instrument.knobs().choosing() || !tile.isEnabled() || tile.instrument.showsHeldKeys(tile.info);
        }
        double getCurrentValue() const override { return tile.instrument.value(tile.info); }
        juce::String getCurrentValueAsString() const override
        {
            const auto source = tile.instrument.knobs().source(tile.info);
            const auto text = tile.instrument.text(tile.info);
            return source.isEmpty() ? text : text + ", " + source;
        }
        void setValue(double value) override
        {
            if (isReadOnly())
                return;
            const auto leavingOff = tile.info.offAbove && value < getCurrentValue() && isOff(tile.info, value);
            const auto wanted = leavingOff ? *tile.info.offAbove : value;
            tile.instrument.set(tile.info, std::clamp(wanted, tile.info.lowest, tile.info.highest));
            tile.refresh();
        }
        void setValueAsString(const juce::String& text) override
        {
            for (size_t choice = 0; choice < tile.info.choices.size(); ++choice)
                if (text.equalsIgnoreCase(toText(tile.info.choices[choice].name)))
                    return setValue(static_cast<double>(choice));
            if (isReadOnly())
                return;
            tile.instrument.setText(tile.info, text);
            tile.refresh();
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
        juce::AccessibilityActions{}.addAction(juce::AccessibilityActionType::press, [this] {
            if (instrument.knobs().choosing())
                instrument.knobs().select(info);
            else if (isEnabled())
                tap();
        });
    return std::make_unique<juce::AccessibilityHandler>(
        *this, juce::AccessibilityRole::slider, actions,
        juce::AccessibilityHandler::Interfaces{std::make_unique<Value>(*this)});
}

} // namespace iconsequence
