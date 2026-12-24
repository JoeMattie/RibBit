#pragma once

#include "app.h"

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
};

class FakeDevice final : public juce::AudioIODevice {
public:
    FakeDevice(const juce::String& deviceName, FakeComputer& owner) : AudioIODevice(deviceName, "Fake"), computer(owner)
    {
    }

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

    void stopByItself() { callback = nullptr; }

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
    }
    void stop() override
    {
        if (auto* stopped = std::exchange(callback, nullptr))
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
    FakeComputer& computer;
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
