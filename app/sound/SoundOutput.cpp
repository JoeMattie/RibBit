#include "SoundOutput.h"

namespace iconsequence {

namespace {
constexpr int checkEveryMilliseconds = 500;
constexpr int checksBetweenRetries = 4;
constexpr int mostFramesAtOnce = 1024;

constexpr auto deviceKey = "sound.device";
constexpr auto bufferKey = "sound.bufferFrames";
constexpr auto lowLatencyKey = "sound.lowLatency";

// The device types the app offers. On Windows that is WASAPI, the system's own sound, shared with
// other programs. Its exclusive mode is left out because it silences everything else.
class SystemDevices final : public juce::AudioDeviceManager {
    void createAudioDeviceTypes(juce::OwnedArray<juce::AudioIODeviceType>& types) override
    {
#if JUCE_WINDOWS
        for (const auto mode : {juce::WASAPIDeviceMode::shared, juce::WASAPIDeviceMode::sharedLowLatency})
            if (auto* type = juce::AudioIODeviceType::createAudioIODeviceType_WASAPI(mode))
                types.add(type);
#else
        AudioDeviceManager::createAudioDeviceTypes(types);
#endif
    }
};

constexpr double millisecondsPerSecond = 1000.0;

double seconds(int frames, double sampleRate)
{
    return sampleRate > 0 ? frames / sampleRate : 0.0;
}
} // namespace

SoundChoice SoundChoice::load(const juce::PropertySet& settings)
{
    return {settings.getValue(deviceKey), juce::jmax(0, settings.getIntValue(bufferKey)),
            settings.getBoolValue(lowLatencyKey)};
}

void SoundChoice::save(juce::PropertySet& settings) const
{
    settings.setValue(deviceKey, device);
    settings.setValue(bufferKey, bufferFrames);
    settings.setValue(lowLatencyKey, lowLatency);
}

void RunningTotal::update(int countNow)
{
    total += juce::jmax(0, countNow - lastCount);
    lastCount = juce::jmax(lastCount, countNow);
}

int combinedDropouts(int bySystem, int byDevice, int lateBlocks)
{
    return bySystem >= 0 ? bySystem : juce::jmax(0, byDevice) + lateBlocks;
}

SoundOutput::SoundOutput(SoundSource& soundSource) : SoundOutput(soundSource, std::make_unique<SystemDevices>()) {}

SoundOutput::SoundOutput(SoundSource& soundSource, std::unique_ptr<juce::AudioDeviceManager> deviceManager)
    : source(soundSource), devices(std::move(deviceManager)), stereo(2, mostFramesAtOnce)
{
    devices->addAudioCallback(this);
    devices->addChangeListener(this);
}

SoundOutput::~SoundOutput()
{
    stopTimer();
    devices->removeChangeListener(this);
    devices->removeAudioCallback(this);
    devices->closeAudioDevice();
}

void SoundOutput::open(const SoundChoice& choice)
{
    chosen = choice;
    isOpen = true;
    connect();
    measureDelay();
    startTimer(checkEveryMilliseconds);
}

SoundStatus SoundOutput::status() const
{
    SoundStatus status;
    status.problem = problem;
    status.dropouts = dropouts.value();

    if (auto* device = playingDevice()) {
        status.device = device->getName();
        status.sampleRate = device->getCurrentSampleRate();
        status.bufferFrames = device->getCurrentBufferSizeSamples();
        status.bufferMilliseconds = millisecondsPerSecond * seconds(status.bufferFrames, status.sampleRate);
        status.delayMilliseconds = millisecondsPerSecond * delaySeconds();
        status.dropoutsAreEstimated = systemDropouts() < 0 && device->getXRunCount() < 0;
    }

    return status;
}

double SoundOutput::delaySeconds() const
{
    const auto* device = playingDevice();
    return device != nullptr ? delay : 0;
}

void SoundOutput::measureDelay()
{
    if (auto* device = playingDevice())
        delay = seconds(device->getOutputLatencyInSamples(), device->getCurrentSampleRate());
}

juce::AudioIODevice* SoundOutput::playingDevice() const
{
    auto* device = devices->getCurrentAudioDevice();
    return device != nullptr && device->isPlaying() ? device : nullptr;
}

void SoundOutput::resetDropouts()
{
    countDropouts();
    dropouts.reset();
}

int SoundOutput::systemDropouts() const
{
#if JUCE_MAC
    return macDropouts.count();
#else
    return -1;
#endif
}

int SoundOutput::dropoutsOnThisDevice() const
{
    const auto* device = devices->getCurrentAudioDevice();
    return combinedDropouts(systemDropouts(), device != nullptr ? device->getXRunCount() : -1, load.getXRunCount());
}

void SoundOutput::countDropouts()
{
    // The system stops counting a moment before the device has stopped. The late blocks must not fill in for it then,
    // because it had already counted them.
    const auto systemCountsNow = systemDropouts() >= 0;
    if (systemCountsNow || !systemHasCounted)
        dropouts.update(dropoutsOnThisDevice());
    systemHasCounted = systemHasCounted || systemCountsNow;
}

juce::StringArray SoundOutput::deviceNames() const
{
    const auto* type = wantedType();
    return type != nullptr ? type->getDeviceNames() : juce::StringArray{};
}

juce::Array<int> SoundOutput::bufferSizes() const
{
    auto* device = devices->getCurrentAudioDevice();
    return device != nullptr ? device->getAvailableBufferSizes() : juce::Array<int>{};
}

bool SoundOutput::hasLowLatencyMode() const
{
#if JUCE_WINDOWS
    return devices->getAvailableDeviceTypes().size() > 1;
#else
    return false;
#endif
}

void SoundOutput::checkDevices()
{
    countDropouts();
    checksUntilRetry = isPlayingOn(wantedDevice()) ? 0 : checksUntilRetry - 1;
    connectIfNeeded();
    measureDelay();
}

void SoundOutput::connectIfNeeded()
{
    const auto wanted = wantedDevice();
    if (isPlayingOn(wanted)) {
        lastDevice = wanted;
        return;
    }

    // Another device is tried at once. The same one has to wait, or a busy device would be opened
    // again and again without a pause.
    if (isOpen && (wanted != lastDevice || checksUntilRetry <= 0))
        connect();
}

juce::AudioIODeviceType* SoundOutput::wantedType() const
{
    const auto& types = devices->getAvailableDeviceTypes();
    return types[chosen.lowLatency && hasLowLatencyMode() ? 1 : 0];
}

juce::String SoundOutput::wantedDevice() const
{
    const auto names = deviceNames();
    if (names.contains(chosen.device))
        return chosen.device;

    return names.isEmpty() ? juce::String{} : names[juce::jmax(0, wantedType()->getDefaultDeviceIndex(false))];
}

bool SoundOutput::isPlayingOn(const juce::String& deviceName) const
{
    return playingDevice() != nullptr && deviceName.isNotEmpty() &&
           devices->getAudioDeviceSetup().outputDeviceName == deviceName;
}

void SoundOutput::connect()
{
    checksUntilRetry = checksBetweenRetries;
    const auto name = wantedDevice();
    lastDevice = name;

    if (name.isEmpty()) {
        devices->closeAudioDevice();
        problem = "No sound device found";
        sendChangeMessage();
        return;
    }

    // Closing first avoids a pause of 1.5 seconds that JUCE makes when it changes type by itself.
    if (const auto type = wantedType()->getTypeName(); type != devices->getCurrentAudioDeviceType()) {
        devices->closeAudioDevice();
        devices->setCurrentAudioDeviceType(type, true);
    }

    juce::AudioDeviceManager::AudioDeviceSetup setup;
    setup.outputDeviceName = name;
    setup.bufferSize = chosen.bufferFrames;
    problem = devices->setAudioDeviceSetup(setup, true);

    if (problem.isEmpty() && !isPlayingOn(name))
        problem = "The sound device did not start";

    sendChangeMessage();
}

void SoundOutput::audioDeviceAboutToStart(juce::AudioIODevice* device)
{
    load.reset(device->getCurrentSampleRate(), device->getCurrentBufferSizeSamples());
#if JUCE_MAC
    macDropouts.follow();
#endif
    systemHasCounted = false;
    dropouts.startAgainFrom(dropoutsOnThisDevice());
    source.prepare(device->getCurrentSampleRate(), device->getCurrentBufferSizeSamples());
}

void SoundOutput::audioDeviceStopped()
{
    countDropouts(); // The next device starts its count again.
}

void SoundOutput::audioDeviceIOCallbackWithContext(const float* const*, int, float* const* outputs, int outputCount,
                                                   int frameCount, const juce::AudioIODeviceCallbackContext&)
{
    const juce::ScopedNoDenormals noDenormals;
    const juce::AudioProcessLoadMeasurer::ScopedTimer timer{load, frameCount};

    if (outputCount == 2) {
        source.process(outputs[0], outputs[1], frameCount);
        return;
    }

    // One output gets both sides mixed together. More than two get left and right, then silence.
    for (int done = 0; done < frameCount;) {
        const auto count = juce::jmin(mostFramesAtOnce, frameCount - done);
        source.process(stereo.getWritePointer(0), stereo.getWritePointer(1), count);

        if (outputCount == 1) {
            juce::FloatVectorOperations::copyWithMultiply(outputs[0] + done, stereo.getReadPointer(0), 0.5f, count);
            juce::FloatVectorOperations::addWithMultiply(outputs[0] + done, stereo.getReadPointer(1), 0.5f, count);
        } else {
            for (int output = 0; output < outputCount; ++output) {
                if (output < 2)
                    juce::FloatVectorOperations::copy(outputs[output] + done, stereo.getReadPointer(output), count);
                else
                    juce::FloatVectorOperations::clear(outputs[output] + done, count);
            }
        }

        done += count;
    }
}

void SoundOutput::changeListenerCallback(juce::ChangeBroadcaster*)
{
    connectIfNeeded();
    measureDelay();
    sendChangeMessage();
}

} // namespace iconsequence
