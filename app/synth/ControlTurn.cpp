#include "ControlTurn.h"

#include <algorithm>

namespace iconsequence {

namespace {
constexpr int millisecondsAfterLastMovement = 300;
constexpr double keyDistance = 0.01;
constexpr double fineKeyDistance = 0.001;
constexpr double notchDistance = 0.03;
constexpr double deltaOfOneNotch = 0.234; // What JUCE reports for one click of an ordinary wheel.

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

void ControlTurn::moveBy(double distance)
{
    if (running && running->lastValue != instrument.value(info))
        end(); // Undone in the middle of the turn, for example. What follows is a new turn.
    if (!running)
        start();

    if (running->betweenStops) {
        const auto stopCount = static_cast<double>(info.stops.size() - 1);
        const double moved = distance * stopCount;
        if (moved != 0) {
            const int direction = moved > 0 ? 1 : -1;
            if (direction != running->moveDirection) {
                running->moveDirection = direction;
                running->traveled = 0;
            }
            running->traveled += moved * direction;
            // A wheel notch comes in a little under one stop, because JUCE gives its delta as float.
            constexpr double oneStop = 1 - 1e-6;
            if (running->traveled >= oneStop) {
                const double behind = direction > 0 ? running->lowerStop : running->upperStop;
                const double index = behind + direction * running->traveled;
                running->position = std::clamp(index / stopCount, 0.0, 1.0);
                running->betweenStops = false;
                instrument.set(info, valueAt(info, running->position));
                running->lastValue = instrument.value(info);
            }
        }
        return;
    }

    running->position = std::clamp(running->position + distance, 0.0, 1.0);
    instrument.set(info, valueAt(info, running->position));
    running->lastValue = instrument.value(info);
}

void ControlTurn::start()
{
    instrument.beginTurn();
    const auto value = instrument.value(info);
    Running next{positionOf(info, value), value};
    if (info.scale == ControlScale::stops) {
        const auto above = std::ranges::lower_bound(info.stops, value);
        if (above == info.stops.end() || *above != value) {
            next.betweenStops = true;
            next.upperStop = static_cast<int>(above - info.stops.begin());
            next.lowerStop = next.upperStop - 1;
        }
    }
    running = next;
}

void ControlTurn::end()
{
    stopTimer();
    heldKey.reset();
    if (running)
        instrument.endTurn();
    running.reset();
}

void ControlTurn::turnWheel(const juce::MouseWheelDetails& wheel)
{
    if (wheel.isInertial)
        return; // The fingers have left the trackpad already.
    const auto sideways = std::abs(wheel.deltaX) > std::abs(wheel.deltaY);
    const auto movement = (sideways ? -wheel.deltaX : wheel.deltaY) * (wheel.isReversed ? -1.0 : 1.0);
    const auto step = stepDistance();
    moveBy(movement / deltaOfOneNotch * (step > 0 ? step : notchDistance));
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
        moveBy(step * (choicesInRow > 1 && isVertical ? -direction * choicesInRow : direction));
    } else {
        const auto leavesOff = direction < 0 && isOff(info, instrument.value(info)); // Off is wider than a fine step.
        moveBy(direction * (modifiers.isShiftDown() && !leavesOff ? fineKeyDistance : keyDistance));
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
