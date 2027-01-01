#include "SoundOutput.h"

namespace iconsequence {

namespace {
#if !defined(__EMSCRIPTEN__)
constexpr int checkEveryMilliseconds = 1000 / OverloadWatch::checksPerSecond;
constexpr int checksBetweenRetries = 4;
constexpr int mostFramesAtOnce = 1024;
constexpr double fadeSeconds = 0.005;
constexpr int longestFadeOutMilliseconds = 200;
#endif

constexpr auto deviceKey = "sound.device";
constexpr auto bufferKey = "sound.bufferFrames";
constexpr auto lowLatencyKey = "sound.lowLatency";

#if !defined(__EMSCRIPTEN__)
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
#endif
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

#if !defined(__EMSCRIPTEN__)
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
    fadeOut();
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
    status.overload = overloadWatch.state();
    status.averageLoad = overloadWatch.averageLoad();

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
    return playingDevice() != nullptr ? delayOfDevice + seconds(source.delayFrames(), rateOfDevice) : 0;
}

void SoundOutput::measureDelay()
{
    if (auto* device = playingDevice()) {
        rateOfDevice = device->getCurrentSampleRate();
        delayOfDevice = seconds(device->getOutputLatencyInSamples(), rateOfDevice);
    }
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
    dropoutsWatched = 0;
}

int SoundOutput::systemDropouts() const
{
#if JUCE_MAC
    return macDropouts.count();
#else
    return -1;
#endif
}

int SoundOutput::dropoutsReportedBy(const juce::AudioIODevice* device) const
{
    return combinedDropouts(systemDropouts(), device != nullptr ? device->getXRunCount() : -1, load.getXRunCount());
}

void SoundOutput::countDropouts()
{
    dropouts.update(dropoutsReportedBy(devices->getCurrentAudioDevice()));
}

void SoundOutput::watchOverload()
{
    countDropouts();
    overloadWatch.update({.secondsTaken = static_cast<double>(nanosecondsTaken.exchange(0)) / 1e9,
                          .secondsMade = seconds(static_cast<int>(framesMade.exchange(0)), sampleRate),
                          .dropouts = dropouts.value() - dropoutsWatched});
    dropoutsWatched = dropouts.value();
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
    watchOverload();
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
    fadeOut();
    const juce::ScopeGuard fadeIn{[this] { isChangingDevice = false; }};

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

// Waits until the listener has heard the end of the fade, or it would be cut off with the device.
void SoundOutput::fadeOut()
{
    silentFrames = 0;
    isChangingDevice = true;

    auto* device = playingDevice();
    if (device == nullptr || !deviceNames().contains(device->getName()))
        return;

    // JUCE's reported delay on Windows can be shorter than the device's queue. Three blocks more leaves room for it.
    const auto framesUntilHeard =
        device->getOutputLatencyInSamples() + 3 * device->getCurrentBufferSizeSamples();
    const auto latest = SoundSource::Clock::now() + std::chrono::milliseconds{longestFadeOutMilliseconds};
    while (silentFrames < framesUntilHeard && SoundSource::Clock::now() < latest)
        juce::Thread::sleep(1);
}

void SoundOutput::audioDeviceAboutToStart(juce::AudioIODevice* device)
{
    sampleRate = device->getCurrentSampleRate();
    volume.reset(sampleRate, fadeSeconds);
    volume.setCurrentAndTargetValue(0);
    load.reset(sampleRate, device->getCurrentBufferSizeSamples());
#if JUCE_MAC
    macDropouts.follow();
#endif
    dropouts.startAgainFrom(dropoutsReportedBy(device));
    source.prepare(sampleRate, device->getCurrentBufferSizeSamples());
}

void SoundOutput::audioDeviceStopped()
{
    countDropouts(); // The next device starts its count again.
}

void SoundOutput::audioDeviceIOCallbackWithContext(const float* const*, int, float* const* outputs, int outputCount,
                                                   int frameCount, const juce::AudioIODeviceCallbackContext&)
{
    const auto askedFor = SoundSource::Clock::now();
    const juce::ScopedNoDenormals noDenormals;
    const bool isChanging = isChangingDevice;
    volume.setTargetValue(isChanging ? 0.0f : 1.0f);

    if (isChanging && !volume.isSmoothing()) {
        for (int output = 0; output < outputCount; ++output)
            juce::FloatVectorOperations::clear(outputs[output], frameCount);
        silentFrames += frameCount;
    } else {
        play(outputs, outputCount, frameCount, askedFor);
        applyVolume(outputs, outputCount, frameCount);
    }

    const std::chrono::nanoseconds taken = SoundSource::Clock::now() - askedFor;
    load.registerRenderTime(std::chrono::duration<double, std::milli>{taken}.count(), frameCount);
    nanosecondsTaken += taken.count();
    framesMade += frameCount;
}

void SoundOutput::play(float* const* outputs, int outputCount, int frameCount, SoundSource::Clock::time_point askedFor)
{
    if (outputCount == 2) {
        source.process(outputs[0], outputs[1], frameCount, askedFor);
        return;
    }

    // One output gets both sides mixed together. More than two get left and right, then silence.
    for (int done = 0; done < frameCount;) {
        const auto count = juce::jmin(mostFramesAtOnce, frameCount - done);
        const std::chrono::duration<double> before{seconds(done, sampleRate)};
        source.process(stereo.getWritePointer(0), stereo.getWritePointer(1), count,
                       askedFor + std::chrono::duration_cast<SoundSource::Clock::duration>(before));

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

void SoundOutput::applyVolume(float* const* outputs, int outputCount, int frameCount)
{
    if (!volume.isSmoothing())
        return;

    for (int frame = 0; frame < frameCount; ++frame) {
        const auto gain = volume.getNextValue();
        for (int output = 0; output < outputCount; ++output)
            outputs[output][frame] *= gain;
    }
}

void SoundOutput::changeListenerCallback(juce::ChangeBroadcaster*)
{
    connectIfNeeded();
    measureDelay();
    sendChangeMessage();
}

#endif

} // namespace iconsequence
