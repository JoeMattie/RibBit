#include "ControlTurn.h"
#include "ValueText.h"
#include "core/model/DrawnWave.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

namespace {
constexpr int millisecondsAfterLastMovement = 300;
constexpr double keyDistance = 0.01;
constexpr double fineKeyDistance = 0.001;
constexpr double notchDistance = 0.03;
constexpr double rounding = 1e-6;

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

// Width is a percent with steps of its own.
bool ControlTurn::goesByPercents() const
{
    return isShownInPercent(info) && stepDistance() == 0;
}

double ControlTurn::stepDistance() const
{
    if (info.scale == ControlScale::stops)
        return 1 / static_cast<double>(info.stops.size() - 1);
    const auto hasSteps = info.scale == ControlScale::choice || info.scale == ControlScale::whole;
    return hasSteps && info.highest > info.lowest ? 1 / (info.highest - info.lowest) : 0;
}

void ControlTurn::turnTo(double position, int holdMilliseconds)
{
    if (running && !instrument.isOpen(*running->turn))
        end();
    if (!running && !start(true))
        return;
    running->toStepAbove = running->toStepBelow = 0;
    moveTo(position, false);
    startTimer(holdMilliseconds);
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
        const auto last = running->last + running->toStepBelow;
        position = std::clamp(position, first, last);
        if (position == first || position == last)
            running->wheel.reset();
    }
    running->position = position;
    const auto value = valueNow();
    // An armed note takes the value that the control has already, too. An earlier note can have changed it by then.
    const auto isForNote = instrument.isNoteArmed() && !running->setting.value;
    const auto isAtStart = value == running->value && !isForNote;
    if (isAtStart && !running->hasMoved)
        return;
    running->hasMoved = true;
    // Trying a saved wave can hide the drawing that was last in this sound's list.
    if (info.control == Control::waveform && value >= instrument.choicesNow(info) && running->setting.drawnWave) {
        instrument.put(info, {std::string{drawnWaveform}, running->setting.drawnWave}, running->turn.get());
        return;
    }
    const auto isAsBefore = isAtStart && !running->isOnlyHeard;
    const auto setting = isAsBefore ? running->setting : instrument.settingAt(info, value, running->setting);
    if (info.control == Control::waveform && instrument.isNoteArmed()) {
        refusedWave.reset();
        if (setting.drawnWave != running->setting.drawnWave)
            refusedWave = RefusedWave{*instrument.controlHere(info), instrument.placeNow(info), position};
    }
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
    auto hand = instrument.keepStill(info);
    const auto value = instrument.placeNow(info);
    const auto position = isList() ? value * stepDistance() : positionOf(info, value);
    running = Running{.turn = std::move(turn),
                      .hand = std::move(hand),
                      .setting = instrument.setting(info),
                      .isOnlyHeard = instrument.isOnlyHeard(info),
                      .value = value,
                      .start = position,
                      .last = isList() ? (instrument.choicesNow(info) - 1) * stepDistance() : 1,
                      .position = position};
    // A pause ends the undo group. The next arrow can still move past a drawing that Write refused.
    if (refusedWave && !isDrag && refusedWave->selected == value && instrument.controlHere(info) == refusedWave->control)
        running->position = refusedWave->position;
    refusedWave.reset();
    if (const auto step = stepDistance(); step > 0 && !isList() && valueAt(info, position) != value) {
        running->toStepBelow = position - std::floor(position / step) * step;
        running->toStepAbove = step - running->toStepBelow;
    }
    return true;
}

double ControlTurn::valueNow() const
{
    const auto way = running->position - running->start;
    // Leaving a value between two steps takes as long as a whole step, and leads to the next one on that side.
    const auto isBetweenSteps = running->toStepBelow > 0;
    if (std::abs(way) < (isBetweenSteps ? stepDistance() - rounding : rounding))
        return running->value;
    if (isList())
        return std::round(std::clamp(running->position, 0.0, running->last) / stepDistance());
    const auto position = running->position + (way > 0 ? -running->toStepBelow : running->toStepAbove);
    const auto value = valueAt(info, std::clamp(position, 0.0, 1.0));
    const auto whole = std::round(value);
    const auto isWhole = std::abs(value - whole) < rounding; // 0.29 * 100 is a little less than 29.
    return goesByPercents() && isWhole ? whole : value;
}

void ControlTurn::end()
{
    stopTimer();
    heldKey.reset();
    running.reset();
}

void ControlTurn::takeBack()
{
    if (running && running->hasMoved && instrument.isOpen(*running->turn))
        instrument.takeBack(info, running->setting, *running->turn);
    end();
}

void ControlTurn::moveWheelBy(double movement)
{
    const auto step = stepDistance();
    if (step == 0) {
        moveBy(movement / WheelNotches::oneNotch * notchDistance, false);
        return;
    }
    if (!beginMovement(movement, false))
        return;

    auto& travel = running->wheel;
    if (!travel)
        travel = WheelTravel{running->position};
    // Convert the sum once so split packets agree even exactly halfway between stops.
    travel->raw += movement;
    moveTo(travel->origin + travel->raw / WheelNotches::oneNotch * step, false);
}

// From between two whole numbers, the first notch goes to the next one.
void ControlTurn::turnPercents(float movement, bool isSmooth)
{
    const auto notches = beginMovement(movement, false) ? running->notches.add(movement, isSmooth) : 0;
    if (notches == 0)
        return;
    const auto percent = valueAt(info, running->position);
    const auto whole = notches > 0 ? std::floor(percent + rounding) : std::ceil(percent - rounding);
    moveTo(positionOf(info, whole + notches), false);
}

void ControlTurn::turnWheel(const juce::MouseWheelDetails& wheel, const juce::ModifierKeys& held)
{
    if (wheel.isInertial)
        return; // The fingers have left the trackpad already.
    if (goesByPercents())
        turnPercents(movementOverValue(wheel, held), wheel.isSmooth);
    else
        moveWheelBy(WheelNotches::evened(movementUp(wheel, held), wheel.isSmooth));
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
