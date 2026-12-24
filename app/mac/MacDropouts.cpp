#include "MacDropouts.h"

#include <CoreAudio/CoreAudio.h>
#include <unistd.h>

#include <algorithm>
#include <type_traits>

namespace iconsequence {

namespace {

constexpr AudioObjectPropertyAddress wholeObject(AudioObjectPropertySelector selector)
{
    return {selector, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain};
}

constexpr auto overload = wholeObject(kAudioDeviceProcessorOverload);

// Called by macOS on a thread of its own.
OSStatus countOne(AudioObjectID, UInt32, const AudioObjectPropertyAddress*, void* total)
{
    ++*static_cast<std::atomic<int>*>(total);
    return noErr;
}

std::vector<AudioObjectID> allDevices()
{
    constexpr auto address = wholeObject(kAudioHardwarePropertyDevices);
    UInt32 bytes = 0;
    if (AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &address, 0, nullptr, &bytes) != noErr)
        return {};
    std::vector<AudioObjectID> devices(bytes / sizeof(AudioObjectID));
    if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &address, 0, nullptr, &bytes, devices.data()) != noErr)
        return {};
    devices.resize(bytes / sizeof(AudioObjectID)); // One may have gone since the first question.
    return devices;
}

juce::String nameOf(AudioObjectID device)
{
    constexpr auto address = wholeObject(kAudioObjectPropertyName);
    CFStringRef name = nullptr;
    UInt32 bytes = sizeof(name);
    if (AudioObjectGetPropertyData(device, &address, 0, nullptr, &bytes, &name) != noErr || name == nullptr)
        return {};
    const auto text = juce::String::fromCFString(name);
    CFRelease(name);
    return text;
}

// JUCE does not play to an output directly but through a device of its own, which only this program
// sees. macOS reports late sound there, and never at the output itself.
bool isMadeByJuce(AudioObjectID device)
{
    return nameOf(device) == "_JucePrivateAggregateDevice_" + juce::String(static_cast<int>(getpid()));
}

bool isPlaying(AudioObjectID device)
{
    constexpr auto address = wholeObject(kAudioDevicePropertyDeviceIsRunning);
    UInt32 answer = 0;
    UInt32 bytes = sizeof(answer);
    return AudioObjectGetPropertyData(device, &address, 0, nullptr, &bytes, &answer) == noErr && answer != 0;
}

} // namespace

static_assert(std::is_same_v<AudioObjectID, std::uint32_t>);

MacDropouts::~MacDropouts()
{
    stopFollowing();
}

void MacDropouts::follow()
{
    stopFollowing();
    total = 0;
    for (const auto device : allDevices())
        if (isMadeByJuce(device) && AudioObjectAddPropertyListener(device, &overload, countOne, &total) == noErr)
            devices.push_back(device);
}

int MacDropouts::count() const
{
    // JUCE keeps its device for as long as it has the output, open or not.
    return std::ranges::any_of(devices, isPlaying) ? total.load() : -1;
}

int MacDropouts::countOnOutput() const
{
    return devices.empty() ? -1 : total.load();
}

void MacDropouts::stopFollowing()
{
    // Fails harmlessly when the device has gone.
    for (const auto device : devices)
        AudioObjectRemovePropertyListener(device, &overload, countOne, &total);
    devices.clear();
}

} // namespace iconsequence
