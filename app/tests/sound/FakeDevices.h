#pragma once

#include "app.h"

#include <algorithm>
#include <chrono>
#include <deque>
#include <vector>

namespace iconsequence::test {

// What the computer can play on in a test. Change it, then call FakeDeviceType::devicesChanged().
struct FakeComputer {
    juce::StringArray outputs{"Speakers", "Headphones"};
    int systemDefault = 0;
    int outputChannels = 2;
    double sampleRate = 48000;
    juce::Array<int> bufferSizes{128, 480, 1024};
    juce::StringArray refusing; // Devices that fail to open.
    int timesOpened = 0;
    int extraDelayFrames = 0; // On top of the usual two buffers.
    int timesAskedForDelay = 0;
    // Devices play on a thread of their own, with the shape of JUCE's on Windows: it waits only while the device has
    // two blocks to play. So a thread that is late goes from one block straight to the next.
    bool playsByItself = false;
    int blocksLate = 0; // How many blocks the device holds before it plays them, like a queue.
    // A device thread that stops once a block is silent, like a queue that never plays the rest.
    bool playsSilentFrames = true;
    std::vector<float> playedLeft;  // What those devices got on the left, all in one line.
    std::vector<float> playedRight; // What those devices got on the right, all in one line. Read them while none plays.
};

class FakeDevice final : public juce::AudioIODevice, private juce::Thread {
public:
    FakeDevice(const juce::String& deviceName, FakeComputer& owner)
        : AudioIODevice(deviceName, "Fake"), Thread(deviceName), computer(owner)
    {
    }
    ~FakeDevice() override { stopThread(-1); }

    // Plays one block, as the sound thread would, and returns it.
    juce::AudioBuffer<float> playBlock(int frames)
    {
        juce::AudioBuffer<float> block(computer.outputChannels, frames);
        for (int channel = 0; channel < block.getNumChannels(); ++channel)
            juce::FloatVectorOperations::fill(block.getWritePointer(channel), 9.0f, frames);
        callback->audioDeviceIOCallbackWithContext(nullptr, 0, block.getArrayOfWritePointers(), block.getNumChannels(),
                                                   frames, {});
        return block;
    }

    void stopByItself()
    {
        const juce::ScopedLock lock{playing};
        callback = nullptr;
    }

    int ownDropouts = -1; // What the device counts itself. -1 when it does not, like most.
    int getXRunCount() const noexcept override { return ownDropouts; }

    juce::StringArray getOutputChannelNames() override
    {
        juce::StringArray names;
        for (int channel = 0; channel < computer.outputChannels; ++channel)
            names.add("Output " + juce::String(channel + 1));
        return names;
    }
    juce::StringArray getInputChannelNames() override { return {}; }
    juce::Array<double> getAvailableSampleRates() override { return {computer.sampleRate}; }
    juce::Array<int> getAvailableBufferSizes() override { return computer.bufferSizes; }
    int getDefaultBufferSize() override { return 480; }

    juce::String open(const juce::BigInteger&, const juce::BigInteger& outputs, double, int frames) override
    {
        ++computer.timesOpened;
        if (computer.refusing.contains(getName()))
            return "This device is busy";
        active.clear();
        for (int channel = 0; channel < computer.outputChannels; ++channel)
            active.setBit(channel, outputs[channel]);
        bufferFrames = frames;
        return {};
    }
    void close() override { bufferFrames = 0; }
    bool isOpen() override { return bufferFrames > 0; }
    void start(juce::AudioIODeviceCallback* newCallback) override
    {
        newCallback->audioDeviceAboutToStart(this);
        callback = newCallback;
        if (computer.playsByItself)
            startThread();
    }
    void stop() override
    {
        juce::AudioIODeviceCallback* stopped = nullptr;
        {
            const juce::ScopedLock lock{playing};
            stopped = std::exchange(callback, nullptr);
        }
        stopThread(-1);
        if (stopped != nullptr)
            stopped->audioDeviceStopped();
    }
    bool isPlaying() override { return callback != nullptr; }
    juce::String getLastError() override { return {}; }
    int getCurrentBufferSizeSamples() override { return bufferFrames; }
    double getCurrentSampleRate() override { return computer.sampleRate; }
    int getCurrentBitDepth() override { return 32; }
    juce::BigInteger getActiveOutputChannels() const override { return active; }
    juce::BigInteger getActiveInputChannels() const override { return {}; }
    int getOutputLatencyInSamples() override
    {
        ++computer.timesAskedForDelay;
        return 2 * bufferFrames + computer.extraDelayFrames;
    }
    int getInputLatencyInSamples() override { return 0; }

private:
    void run() override
    {
        using Clock = std::chrono::steady_clock;
        using Seconds = std::chrono::duration<double>;
        const Seconds blockLasts{bufferFrames / computer.sampleRate};
        Seconds toPlay{0};
        bool playedSound = false;
        std::deque<juce::AudioBuffer<float>> waiting;
        for (auto last = Clock::now(); !threadShouldExit();) {
            if (const juce::ScopedLock lock{playing}; callback != nullptr) {
                auto block = playBlock(bufferFrames);
                const auto magnitude = block.getMagnitude(0, bufferFrames);
                playedSound = playedSound || magnitude > 0.0f;
                if (!computer.playsSilentFrames && playedSound && magnitude == 0.0f)
                    break;

                waiting.push_back(std::move(block));
                if (static_cast<int>(waiting.size()) > computer.blocksLate) {
                    const auto& played = waiting.front();
                    computer.playedLeft.insert(computer.playedLeft.end(), played.getReadPointer(0),
                                               played.getReadPointer(0) + bufferFrames);
                    if (played.getNumChannels() > 1)
                        computer.playedRight.insert(computer.playedRight.end(), played.getReadPointer(1),
                                                    played.getReadPointer(1) + bufferFrames);
                    waiting.pop_front();
                }
            }
            toPlay += blockLasts;
            do {
                const auto now = Clock::now();
                toPlay = std::max(Seconds{toPlay - (now - last)}, Seconds{0});
                last = now;
            } while (toPlay > blockLasts && !wait(1));
        }
    }

    FakeComputer& computer;
    juce::CriticalSection playing;
    juce::AudioIODeviceCallback* callback = nullptr;
    juce::BigInteger active;
    int bufferFrames = 0;
};

class FakeDeviceType final : public juce::AudioIODeviceType {
public:
    explicit FakeDeviceType(FakeComputer& owner) : AudioIODeviceType("Fake"), computer(owner) {}

    void devicesChanged()
    {
        scanForDevices();
        callDeviceChangeListeners();
    }

    void scanForDevices() override { names = computer.outputs; }
    juce::StringArray getDeviceNames(bool wantInputs) const override
    {
        return wantInputs ? juce::StringArray{} : names;
    }
    int getDefaultDeviceIndex(bool) const override { return computer.systemDefault; }
    int getIndexOfDevice(juce::AudioIODevice* device, bool) const override
    {
        return device != nullptr ? names.indexOf(device->getName()) : -1;
    }
    bool hasSeparateInputsAndOutputs() const override { return true; }
    juce::AudioIODevice* createDevice(const juce::String& output, const juce::String&) override
    {
        return new FakeDevice(output, computer);
    }

private:
    FakeComputer& computer;
    juce::StringArray names;
};

class FakeDeviceManager final : public juce::AudioDeviceManager {
public:
    explicit FakeDeviceManager(FakeComputer& owner) : computer(owner) {}
    FakeDeviceType& type() { return dynamic_cast<FakeDeviceType&>(*getAvailableDeviceTypes()[0]); }
    FakeDevice* device() { return dynamic_cast<FakeDevice*>(getCurrentAudioDevice()); }

private:
    void createAudioDeviceTypes(juce::OwnedArray<juce::AudioIODeviceType>& types) override
    {
        types.add(new FakeDeviceType(computer));
    }

    FakeComputer& computer;
};

} // namespace iconsequence::test
