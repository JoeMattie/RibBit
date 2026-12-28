#include "ControlTurn.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

namespace {
constexpr int millisecondsAfterLastMovement = 300;
constexpr double keyDistance = 0.01;
constexpr double fineKeyDistance = 0.001;
constexpr double notchDistance = 0.03;
constexpr double continuousWheelNotch = 0.234;
constexpr double steppedWheelNotch = 15.0 / 64.0; // 120 native Windows units, divided by 512 by JUCE.

// 1 for up or right, -1 for down or left, and 0 for any other key.
int directionOf(int keyCode)
{
    if (keyCode == juce::KeyPress::upKey || keyCode == juce::KeyPress::rightKey)
        return 1;
    if (keyCode == juce::KeyPress::downKey || keyCode == juce::KeyPress::leftKey)
        return -1;
    return 0;
}
} // namespace

ControlTurn::ControlTurn(OpenInstrument& openInstrument, const ControlInfo& control)
    : instrument(openInstrument), info(control)
{
}

ControlTurn::~ControlTurn()
{
    end();
}

bool ControlTurn::isList() const
{
    return info.scale == ControlScale::choice;
}

double ControlTurn::stepDistance() const
{
    if (info.scale == ControlScale::stops)
        return 1 / static_cast<double>(info.stops.size() - 1);
    const auto hasSteps = info.scale == ControlScale::choice || info.scale == ControlScale::whole;
    return hasSteps && info.highest > info.lowest ? 1 / (info.highest - info.lowest) : 0;
}

void ControlTurn::moveBy(double distance, bool isDrag)
{
    if (!beginMovement(distance, isDrag))
        return;
    running->wheel.reset();
    moveTo(running->position + distance, isDrag);
}

void ControlTurn::moveTo(double position, bool isDrag)
{
    // Only a finger can be past the end, and has to come back from there. The wheel and the keys turn at once.
    if (!isDrag || stepDistance() == 0) {
        const auto first = -running->toStepAbove;
        const auto last = lastPlace() + running->toStepBelow;
        position = std::clamp(position, first, last);
        if (position == first || position == last)
            running->wheel.reset();
    }
    running->position = position;
    const auto value = valueNow();
    running->hasChangedValue |= value != running->value;
    // An automation note that somebody turned away and back again keeps the value, so the song comes back to it there.
    const auto isForNote = instrument.isNoteArmed() && !running->setting.value && running->hasChangedValue;
    const auto isAsBefore = value == running->value && !isForNote;
    const auto setting = isAsBefore ? running->setting : instrument.settingAt(info, value, running->setting);
    instrument.put(info, setting, running->turn.get());
}

bool ControlTurn::beginMovement(double movement, bool isDrag)
{
    if (movement == 0)
        return false; // Such as a release where the finger already was. It must not end the turn of another control.
    if (running && !instrument.isOpen(*running->turn))
        end();
    return running || start(isDrag);
}

bool ControlTurn::start(bool isDrag)
{
    auto turn = instrument.beginTurn(isDrag, &info);
    if (!turn)
        return false;
    const auto value = instrument.placeNow(info);
    const auto position = isList() ? value * stepDistance() : positionOf(info, value);
    running = Running{.turn = std::move(turn),
                      .setting = instrument.setting(info),
                      .value = value,
                      .start = position,
                      .position = position};
    if (const auto step = stepDistance(); step > 0 && !isList() && valueAt(info, position) != value) {
        running->toStepBelow = position - std::floor(position / step) * step;
        running->toStepAbove = step - running->toStepBelow;
    }
    return true;
}

double ControlTurn::valueNow() const
{
    constexpr double rounding = 1e-6; // JUCE gives the movement of the wheel as float.
    const auto way = running->position - running->start;
    // Leaving a value between two steps takes as long as a whole step, and leads to the next one on that side.
    const auto isBetweenSteps = running->toStepBelow > 0;
    if (std::abs(way) < (isBetweenSteps ? stepDistance() - rounding : rounding))
        return running->value;
    if (isList())
        return std::round(std::clamp(running->position, 0.0, lastPlace()) / stepDistance());
    const auto position = running->position + (way > 0 ? -running->toStepBelow : running->toStepAbove);
    return valueAt(info, std::clamp(position, 0.0, 1.0));
}

// The list of waves can go on after the choices in the table. A drawn wave that the person does not keep is the last one
// there, and gone from it as soon as another one is chosen. This turn can still lead back to it.
double ControlTurn::lastPlace() const
{
    return isList() ? std::max((instrument.choicesNow(info) - 1) * stepDistance(), running->start) : 1;
}

void ControlTurn::end()
{
    stopTimer();
    heldKey.reset();
    running.reset();
}

void ControlTurn::takeBack()
{
    if (running && instrument.isOpen(*running->turn))
        instrument.takeBack(info, running->setting, *running->turn);
    end();
}

void ControlTurn::moveWheelBy(double movement, double step)
{
    if (step == 0) {
        moveBy(movement / continuousWheelNotch * notchDistance, false);
        return;
    }
    if (!beginMovement(movement, false))
        return;

    auto& travel = running->wheel;
    if (!travel)
        travel = WheelTravel{running->position};
    // Convert the sum once so split packets agree even exactly halfway between stops.
    travel->raw += movement;
    moveTo(travel->origin + travel->raw / steppedWheelNotch * step, false);
}

void ControlTurn::turnWheel(const juce::MouseWheelDetails& wheel)
{
    if (wheel.isInertial)
        return; // The fingers have left the trackpad already.
    const auto sideways = std::abs(wheel.deltaX) > std::abs(wheel.deltaY);
    const auto movement = (sideways ? -wheel.deltaX : wheel.deltaY) * (wheel.isReversed ? -1.0 : 1.0);
    moveWheelBy(movement, stepDistance());
    startTimer(millisecondsAfterLastMovement);
}

bool ControlTurn::pressKey(const juce::KeyPress& key, int choicesInRow)
{
    const auto direction = directionOf(key.getKeyCode());
    const auto modifiers = key.getModifiers();
    if (direction == 0 || modifiers.isCommandDown() || modifiers.isCtrlDown() || modifiers.isAltDown())
        return false;

    if (const auto step = stepDistance(); step > 0) {
        const auto isVertical =
            key.getKeyCode() == juce::KeyPress::upKey || key.getKeyCode() == juce::KeyPress::downKey;
        // In rows, the next choice is to the right and below, so down goes forwards there.
        moveBy(step * (choicesInRow > 1 && isVertical ? -direction * choicesInRow : direction), false);
    } else {
        const auto leavesOff = direction < 0 && isOff(info, instrument.value(info)); // Off is wider than a fine step.
        moveBy(direction * (modifiers.isShiftDown() && !leavesOff ? fineKeyDistance : keyDistance), false);
    }
    heldKey = key.getKeyCode();
    startTimer(millisecondsAfterLastMovement);
    return true;
}

void ControlTurn::timerCallback()
{
    if (!heldKey || !juce::KeyPress::isKeyCurrentlyDown(*heldKey))
        end();
}

} // namespace iconsequence
