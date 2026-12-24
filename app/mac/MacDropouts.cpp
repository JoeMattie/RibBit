#include "MacDropouts.h"

#include <CoreAudio/CoreAudio.h>

#include <type_traits>
#include <vector>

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

bool hasOutputs(AudioObjectID device)
{
    constexpr AudioObjectPropertyAddress address{kAudioDevicePropertyStreams, kAudioObjectPropertyScopeOutput,
                                                 kAudioObjectPropertyElementMain};
    UInt32 bytes = 0;
    return AudioObjectGetPropertyDataSize(device, &address, 0, nullptr, &bytes) == noErr && bytes > 0;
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

AudioObjectID findOutput(const juce::String& name)
{
    if (name.isNotEmpty())
        for (const auto device : allDevices())
            if (hasOutputs(device) && nameOf(device) == name)
                return device;
    return kAudioObjectUnknown;
}

} // namespace

static_assert(std::is_same_v<AudioObjectID, std::uint32_t> && kAudioObjectUnknown == 0);

MacDropouts::~MacDropouts()
{
    stopFollowing();
}

void MacDropouts::follow(const juce::String& deviceName)
{
    stopFollowing();
    total = 0;
    const auto found = findOutput(deviceName);
    if (found != kAudioObjectUnknown && AudioObjectAddPropertyListener(found, &overload, countOne, &total) == noErr)
        device = found;
}

int MacDropouts::count() const
{
    return device != kAudioObjectUnknown ? total.load() : -1;
}

void MacDropouts::stopFollowing()
{
    // Fails harmlessly when the device has gone.
    if (device != kAudioObjectUnknown)
        AudioObjectRemovePropertyListener(device, &overload, countOne, &total);
    device = kAudioObjectUnknown;
}

} // namespace iconsequence
