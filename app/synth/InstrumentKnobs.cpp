#include "InstrumentKnobs.h"
#include "../shell/LastInput.h"
#include "ToText.h"

namespace iconsequence {

namespace {
constexpr int turnMilliseconds = 500;
constexpr int newPlaceAfterPause = 8;

Control sliderOf(Control control)
{
    if (control == Control::lfoSteps)
        return Control::lfoHz;
    if (control == Control::lengthSteps)
        return Control::lengthMs;
    return control;
}

bool atSlider(const ControlInfo& info, int value, double current)
{
    return valueAt(info, value / 127.0) == current ||
           std::abs(positionOf(info, current) * 127 - value) <= 0.5;
}
} // namespace

juce::String InstrumentKnobs::Knob::key() const
{
    return "knobs." + juce::String(channel) + "." + juce::String(number) + "." + name;
}

InstrumentKnobs::InstrumentKnobs(AppContext& app, OpenInstrument& open) : context(app), instrument(open)
{
    for (const auto& key : context.settings.getAllProperties().getAllKeys()) {
        if (!key.startsWith("knobs."))
            continue;
        const auto channel = key.substring(6);
        const auto number = channel.fromFirstOccurrenceOf(".", false, false);
        const Knob knob{number.fromFirstOccurrenceOf(".", false, false), channel.getIntValue(), number.getIntValue()};
        const auto id = context.settings.getValue(key);
        for (const auto& info : instrument.controls())
            if (id == toText(info.id) && !info.choicesInView && !info.hidden && key == knob.key())
                ties.push_back({knob, sliderOf(info.control)});
    }
    context.midi.addListener(this);
}

InstrumentKnobs::~InstrumentKnobs()
{
    context.midi.removeListener(this);
}

bool InstrumentKnobs::available() const
{
    return context.midi.hasKeyboards() || !ties.empty();
}

void InstrumentKnobs::begin()
{
    choice = Choice{};
    for (auto& tie : ties)
        tie.release();
    onChange();
}

void InstrumentKnobs::done()
{
    choice.reset();
    onChange();
}

void InstrumentKnobs::select(const ControlInfo& info)
{
    choice = Choice{&info};
    onChange();
}

const InstrumentKnobs::Tie* InstrumentKnobs::tieFor(const ControlInfo& info) const
{
    const auto found = std::ranges::find(ties, sliderOf(info.control), &Tie::slider);
    return found == ties.end() ? nullptr : &*found;
}

bool InstrumentKnobs::canTakeOff() const
{
    return choice && choice->slider && tieFor(*choice->slider);
}

void InstrumentKnobs::takeOff()
{
    const auto knob = tieFor(*choice->slider)->knob;
    context.settings.removeValue(knob.key());
    std::erase_if(ties, [&](const Tie& tie) { return tie.knob == knob; });
    choice = Choice{};
    onChange();
}

juce::String InstrumentKnobs::hint() const
{
    if (!choice || !choice->slider)
        return "Tap a slider, then turn a knob of your keyboard.";
    if (const auto* tie = tieFor(*choice->slider)) {
        if (std::ranges::count(ties, tie->slider, &Tie::slider) > 1)
            return "Take off removes the first assignment. " + source(*choice->slider);
        return source(*choice->slider) + ". Turn another knob on this keyboard to replace it.";
    }
    return "Turn a knob through three positions for " + toText(choice->slider->name) + ".";
}

juce::String InstrumentKnobs::label(const ControlInfo& info) const
{
    const auto count = std::ranges::count(ties, sliderOf(info.control), &Tie::slider);
    if (count > 1)
        return juce::String(static_cast<int>(count)) + " knobs";
    if (const auto* tie = tieFor(info))
        return "Knob " + juce::String(tie->knob.number);
    return {};
}

juce::String InstrumentKnobs::source(const ControlInfo& info) const
{
    juce::StringArray sources;
    for (const auto& tie : ties)
        if (tie.slider == sliderOf(info.control))
            sources.add("Knob " + juce::String(tie.knob.number) + " on " + tie.knob.name + " (channel " +
                        juce::String(tie.knob.channel) + ")");
    return sources.joinIntoString(", ");
}

std::optional<float> InstrumentKnobs::waiting(const ControlInfo& info) const
{
    for (const auto& tie : ties)
        if (tie.target == &info && tie.previous >= 0 && !atSlider(info, tie.previous, instrument.value(info)))
            return static_cast<float>(tie.previous) / 127.0f;
    return {};
}

void InstrumentKnobs::midiKeyboardGone(int keyboard)
{
    for (auto& tie : ties)
        if (tie.keyboard == keyboard)
            tie.release();
    if (choice)
        choice->candidate.reset();
}

void InstrumentKnobs::midiKeyboardsChanged()
{
    onChange();
}

void InstrumentKnobs::learn(const Knob& knob, int value)
{
    if (!choice->slider)
        return;
    if (choice->candidate != knob) {
        choice->candidate = knob;
        choice->beforeLast = -1;
        choice->last = value;
        return;
    }
    if (choice->last == value)
        return;
    const auto before = choice->beforeLast;
    choice->beforeLast = std::exchange(choice->last, value);
    if (before < 0 || before == value)
        return;

    const auto slider = sliderOf(choice->slider->control);
    std::erase_if(ties, [&](const Tie& tie) {
        if (tie.knob == knob)
            return true;
        if (tie.slider != slider || tie.knob.name != knob.name)
            return false;
        context.settings.removeValue(tie.knob.key());
        return true;
    });
    ties.push_back({knob, slider});
    context.settings.setValue(knob.key(), toText(controlInfo(slider).id));
    choice = Choice{};
    onChange();
}

bool InstrumentKnobs::blocked() const
{
    return !LastInput::isAppInFront() || !context.panels.isPageInReach() ||
           juce::Component::getNumCurrentlyModalComponents() != 0;
}

void InstrumentKnobs::midiCame(int keyboard, const juce::MidiMessage& message, std::chrono::microseconds age)
{
    if (!message.isController())
        return;
    const Knob knob{context.midi.nameOfKeyboard(keyboard), message.getChannel(), message.getControllerNumber()};
    if (knob.number >= 120 || knob.number == 64 || knob.number == 32)
        return;
    const auto value = message.getControllerValue();
    const bool ignore = blocked() || age > std::chrono::seconds{1};
    if (choice) {
        if (!ignore)
            learn(knob, value);
        return;
    }
    auto tie = std::ranges::find(ties, knob, &Tie::knob);
    if (tie == ties.end())
        return;
    if (ignore) {
        tie->release();
        return;
    }
    move(*tie, keyboard, value, context.workspace.keyClock() - age);
    onPosition();
}

void InstrumentKnobs::move(Tie& tie, int keyboard, int value, WaitingKeys::Time when)
{
    const auto target = std::ranges::find_if(instrument.controls(), [&](const ControlInfo& info) {
        return sliderOf(info.control) == tie.slider && instrument.isShown(info);
    });
    if (target == instrument.controls().end() || !instrument.canChange(*target)) {
        tie.release();
        return;
    }
    const auto previous = std::exchange(tie.previous, value);
    const auto pause = when - std::exchange(tie.when, when);
    const bool changed = tie.target != &*target || tie.keyboard != keyboard;
    tie.keyboard = keyboard;
    tie.target = &*target;
    if (changed || previous < 0 || pause > std::chrono::milliseconds{turnMilliseconds}) {
        tie.movingFrom.reset();
        tie.turn.reset();
        if (changed || previous < 0 || std::abs(previous - value) > newPlaceAfterPause) {
            if (!atSlider(*target, value, instrument.value(*target)))
                context.workspace.say(toText(target->name) + " waits for your knob at " + instrument.text(*target) + ".");
            return;
        }
    }
    const auto current = instrument.value(*target);
    if (tie.movingFrom) {
        if (tie.turn->isTurning() && current == *tie.movingFrom)
            return; // The next tick goes towards the newest position, even after a reversal.
        tie.movingFrom.reset();
    }
    const auto place = positionOf(*target, current) * 127;
    const auto crossed = (previous - place) * (value - place) <= 0;
    if (previous == value || (!crossed && !atSlider(*target, previous, current)))
        return;
    if (!tie.turn)
        tie.turn = std::make_unique<ControlTurn>(instrument, *target);
    advance(tie);
}

void InstrumentKnobs::advance(Tie& tie)
{
    constexpr double mostPerTick = 8.0 / 127;
    constexpr int tickMilliseconds = 10;
    const auto& info = *tie.target;
    const auto from = positionOf(info, instrument.value(info));
    const auto to = tie.previous / 127.0;
    if (info.scale == ControlScale::choice || tie.turn->stepDistance() > mostPerTick ||
        std::abs(to - from) <= mostPerTick) {
        tie.movingFrom.reset();
        tie.turn->turnTo(to, turnMilliseconds);
        return;
    }
    const auto before = instrument.value(info);
    tie.turn->turnTo(from + std::copysign(mostPerTick, to - from), turnMilliseconds);
    if (instrument.value(info) == before) {
        tie.release();
        return;
    }
    tie.movingFrom = instrument.value(info);
    if (!isTimerRunning())
        startTimer(tickMilliseconds);
}

void InstrumentKnobs::timerCallback()
{
    bool moving = false;
    for (auto& tie : ties) {
        if (!tie.movingFrom)
            continue;
        const auto& info = *tie.target;
        if (blocked() || !tie.turn->isTurning() || !instrument.isShown(info) || !instrument.canChange(info) ||
            instrument.value(info) != *tie.movingFrom) {
            tie.release();
            continue;
        }
        advance(tie);
        moving |= tie.movingFrom.has_value();
    }
    if (!moving)
        stopTimer();
}

} // namespace iconsequence
