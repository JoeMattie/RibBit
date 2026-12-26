#include "ControlTurn.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

namespace {
constexpr int millisecondsAfterLastMovement = 300;
constexpr double keyDistance = 0.01;
constexpr double fineKeyDistance = 0.001;
constexpr double notchDistance = 0.03;
constexpr double deltaOfOneNotch = 0.234; // The nominal size of one click of an ordinary wheel.
// What JUCE reports for a click of an ordinary wheel: 15/64 on a Mac, and up to 0.25 on Windows.
constexpr double leastRealNotch = deltaOfOneNotch;
constexpr double greatestRealNotch = 0.25;
constexpr double floatSlack = 1e-6;

// A whole number of real notches counts as exactly that many, so that the part of a step that an end clips
// can never make a notch back fall short of the next stop. Fractions of a notch add up as before.
double notchesOf(double movement)
{
    const auto notches = movement / deltaOfOneNotch;
    const auto whole = std::round(notches);
    if (whole == 0)
        return notches;
    const auto size = std::abs(movement / whole);
    return size >= leastRealNotch - floatSlack && size <= greatestRealNotch + floatSlack ? whole : notches;
}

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

double ControlTurn::stepDistance() const
{
    if (info.scale == ControlScale::stops)
        return 1 / static_cast<double>(info.stops.size() - 1);
    const auto hasSteps = info.scale == ControlScale::choice || info.scale == ControlScale::whole;
    return hasSteps && info.highest > info.lowest ? 1 / (info.highest - info.lowest) : 0;
}

void ControlTurn::moveBy(double distance, bool isDrag)
{
    if (distance == 0)
        return; // Such as a release where the finger already was. It must not end the turn of another control.
    if (running && !instrument.isOpen(*running->turn))
        end();
    if (!running && !start(isDrag))
        return;

    running->position += distance;
    // Only a finger can be past the end, and has to come back from there. The wheel and the keys turn at once.
    if (!isDrag || stepDistance() == 0)
        running->position = std::clamp(running->position, -running->toStepAbove, 1 + running->toStepBelow);
    const auto value = valueNow();
    instrument.put(info, value == running->value ? running->setting : toStore(info, value), running->turn.get());
}

bool ControlTurn::start(bool isDrag)
{
    auto turn = instrument.beginTurn(isDrag);
    if (!turn)
        return false;
    const auto value = instrument.value(info);
    const auto position = positionOf(info, value);
    running = Running{std::move(turn), instrument.setting(info), value, position, position};
    if (const auto step = stepDistance(); step > 0 && valueAt(info, position) != value) {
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
    const auto position = running->position + (way > 0 ? -running->toStepBelow : running->toStepAbove);
    return valueAt(info, std::clamp(position, 0.0, 1.0));
}

void ControlTurn::end()
{
    stopTimer();
    heldKey.reset();
    running.reset();
}

void ControlTurn::turnWheel(const juce::MouseWheelDetails& wheel)
{
    if (wheel.isInertial)
        return; // The fingers have left the trackpad already.
    const auto sideways = std::abs(wheel.deltaX) > std::abs(wheel.deltaY);
    const auto movement = (sideways ? -wheel.deltaX : wheel.deltaY) * (wheel.isReversed ? -1.0 : 1.0);
    const auto step = stepDistance();
    const auto moved = step > 0 ? notchesOf(movement) * step : movement / deltaOfOneNotch * notchDistance;
    moveBy(moved, false);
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
