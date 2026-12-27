#include "MidiKeyboards.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace iconsequence {

namespace {

juce::StringArray namesOf(const std::vector<juce::MidiDeviceInfo>& infos)
{
    juce::StringArray names;
    for (const auto& info : infos)
        names.add(info.name);
    return names;
}

/// These come all the time, and would hide everything else.
bool isTicking(const juce::MidiMessage& message)
{
    return message.isMidiClock() || message.isActiveSense();
}

/// A message brings the time at which it came. One without a time, or slightly in the future, counts as new.
/// A 32-bit counter of milliseconds starts again every 2^32 ms, as the Core MIDI time stamps on a Mac do.
std::chrono::microseconds ageOf(const juce::MidiMessage& message, double nowInSeconds)
{
    constexpr double wrap = 4294967296.0 * 0.001;
    if (message.getTimeStamp() <= 0)
        return {};
    double age = std::fmod(nowInSeconds - message.getTimeStamp(), wrap);
    if (age < 0)
        age += wrap;
    if (age > wrap * 0.5) // A stamp slightly in the future counts as new.
        age = 0;
    const std::chrono::duration<double> seconds{age > 0 ? age : 0};
    return std::chrono::duration_cast<std::chrono::microseconds>(seconds);
}

} // namespace

MidiKeyboards::~MidiKeyboards()
{
    keyboards.clear(); // From here on, nothing comes any more.
    cancelPendingUpdate();
}

void MidiKeyboards::open(std::unique_ptr<MidiInputs> inputsToUse)
{
    jassert(inputs == nullptr);
    inputs = std::move(inputsToUse);
    inputs->onChange = [this] {
        mayHaveGone = true;
        triggerAsyncUpdate();
    };
    for (const auto& info : inputs->connected()) {
        const int number = ++lastNumber;
        auto connection = inputs->open(info, [this, number](const auto& message) { receive(number, message); });
        if (connection != nullptr)
            keyboards.push_back({number, info, std::move(connection)});
        else
            refused.push_back(info);
    }
    listeners.call([](Listener& listener) { listener.midiKeyboardsChanged(); });
}

void MidiKeyboards::receive(int keyboard, const juce::MidiMessage& message)
{
    {
        const std::scoped_lock lock{mutex};
        waiting.push_back({keyboard, message});
    }
    triggerAsyncUpdate();
}

void MidiKeyboards::handleAsyncUpdate()
{
    std::vector<Event> came;
    {
        const std::scoped_lock lock{mutex};
        came.swap(waiting);
    }
    const double now = clock(); // Once, so that the times between them stay.
    for (const Event& event : came) {
        if (find(event.keyboard) == nullptr)
            continue; // Or a key could go down that never goes up.
        if (!isTicking(event.message))
            last = event;
        const auto age = ageOf(event.message, now);
        listeners.call([&](Listener& listener) { listener.midiCame(event.keyboard, event.message, age); });
    }
    if (std::exchange(mayHaveGone, false))
        closeThoseThatWent();
}

void MidiKeyboards::closeThoseThatWent()
{
    const auto connected = inputs->connected();
    const auto isConnected = [&connected](const juce::MidiDeviceInfo& info) {
        return std::ranges::find(connected, info.identifier, &juce::MidiDeviceInfo::identifier) != connected.end();
    };
    const auto lostBefore = lost.size();
    std::erase_if(refused, [&](const auto& info) {
        const bool hasGone = !isConnected(info);
        if (hasGone)
            lost.push_back(info);
        return hasGone;
    });

    std::vector<int> gone;
    std::erase_if(keyboards, [&](const Keyboard& keyboard) {
        const bool hasGone = !keyboard.connection->isAlive() || !isConnected(keyboard.info);
        if (hasGone) {
            gone.push_back(keyboard.number);
            lost.push_back(keyboard.info);
        }
        return hasGone;
    });
    for (const int number : gone)
        listeners.call([number](Listener& listener) { listener.midiKeyboardGone(number); });
    if (lost.size() != lostBefore)
        listeners.call([](Listener& listener) { listener.midiKeyboardsChanged(); });
}

const MidiKeyboards::Keyboard* MidiKeyboards::find(int number) const
{
    const auto found = std::ranges::find(keyboards, number, &Keyboard::number);
    return found != keyboards.end() ? &*found : nullptr;
}

juce::String MidiKeyboards::problem() const
{
    const auto names = namesOf(refused);
    return names.isEmpty() ? juce::String{} : cannotUse(names.joinIntoString(", "), names.size());
}

KeyboardNames MidiKeyboards::names() const
{
    KeyboardNames all{.refused = namesOf(refused), .lost = namesOf(lost)};
    for (const Keyboard& keyboard : keyboards)
        all.open.add(keyboard.info.name);
    if (all.open.isEmpty() || !all.refused.isEmpty() || !all.lost.isEmpty())
        all.advice = ICONSEQUENCE_PRODUCT_NAME " looks for keyboards when it starts.";
    return all;
}

juce::String MidiKeyboards::status() const
{
    if (keyboards.empty())
        return problem();
    if (const auto* from = last ? find(last->keyboard) : nullptr)
        return "Last from " + from->info.name + ": " + wordsFor(last->message);
    return "Connected: " + names().open.joinIntoString(", ") + ". Nothing has come from there yet.";
}

juce::String cannotUse(const juce::String& names, int count)
{
    return ICONSEQUENCE_PRODUCT_NAME " cannot use " + names + ". Another program may be using " +
           (count == 1 ? "it." : "them.");
}

juce::String wordsFor(const juce::MidiMessage& message)
{
    if (message.isMidiStart())
        return "start";
    if (message.isMidiContinue())
        return "continue";
    if (message.isMidiStop())
        return "stop";

    const auto number = [](int value) { return juce::String(value); };
    const juce::String channel = " (channel " + number(message.getChannel()) + ")";
    if (message.isNoteOn())
        return "key " + number(message.getNoteNumber()) + ", velocity " + number(message.getVelocity()) + channel;
    if (message.isNoteOff())
        return "key " + number(message.getNoteNumber()) + " let go" + channel;
    if (message.isAftertouch())
        return "key " + number(message.getNoteNumber()) + ", pressure " + number(message.getAfterTouchValue()) +
               channel;
    if (message.isController())
        return "knob " + number(message.getControllerNumber()) + ", value " + number(message.getControllerValue()) +
               channel;
    if (message.isPitchWheel())
        return "pitch wheel, value " + number(message.getPitchWheelValue()) + channel;
    if (message.isChannelPressure())
        return "pressure " + number(message.getChannelPressureValue()) + channel;
    if (message.isProgramChange())
        return "program " + number(message.getProgramChangeNumber()) + channel;
    constexpr int mostBytes = 8;
    return "other message, " +
           juce::String::toHexString(message.getRawData(), juce::jmin(mostBytes, message.getRawDataSize()));
}

} // namespace iconsequence
