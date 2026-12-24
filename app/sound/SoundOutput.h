#pragma once

#include "SoundSource.h"

namespace iconsequence {

// What the person chose. The defaults suit almost everyone.
struct SoundChoice {
    juce::String device;     // Empty means "whatever the system uses", and follows it when it changes.
    int bufferFrames = 0;    // 0 leaves it to the system.
    bool lowLatency = false; // Windows only: smaller buffers, shared with other programs.

    static SoundChoice load(const juce::PropertySet&);
    void save(juce::PropertySet&) const;

    friend bool operator==(const SoundChoice&, const SoundChoice&) = default;
};

struct SoundStatus {
    juce::String device;  // Empty when no sound is running.
    juce::String problem; // Plain English. Empty when all is well.
    double sampleRate = 0;
    int bufferFrames = 0;
    double bufferMilliseconds = 0;
    double delayMilliseconds = 0; // From the engine making a sound to the device playing it.
    int dropouts = 0;             // Since the app started or the count was reset.
    bool dropoutsAreEstimated = false;

    bool isRunning() const { return device.isNotEmpty(); }
};

// Adds up a count that starts again from zero whenever the device is reopened.
class RunningTotal {
public:
    void update(int countNow);
    void reset() { total = 0; }
    int value() const { return total; }

private:
    int total = 0;
    int lastCount = 0;
};

// Plays a SoundSource on the computer's sound device and keeps it playing: when the device in use
// disappears it moves to the system's own choice, and it moves back when the chosen one returns.
//
// Tells its change listeners when anything in status() other than the dropout count may have changed.
// Everything here is for the screen's thread.
class SoundOutput final : public juce::ChangeBroadcaster,
                          private juce::AudioIODeviceCallback,
                          private juce::ChangeListener,
                          private juce::Timer {
public:
    explicit SoundOutput(SoundSource&);
    // For tests, which bring their own devices.
    SoundOutput(SoundSource&, std::unique_ptr<juce::AudioDeviceManager>);
    ~SoundOutput() override;

    // Starts sound, or restarts it with other settings.
    void open(const SoundChoice&);

    const SoundChoice& choice() const { return chosen; }
    SoundStatus status() const;
    void resetDropouts();

    // How long a sound takes from the engine to the listener's ears, read fresh on every call.
    // 0 when no sound is running. The engine's playhead runs ahead of what is heard by this much.
    double delaySeconds() const;

    juce::StringArray deviceNames() const;
    juce::Array<int> bufferSizes() const;
    bool hasLowLatencyMode() const;

    // Looks at the devices again. Runs by itself on every device change and twice a second.
    void checkDevices();

private:
    juce::AudioIODeviceType* wantedType() const;
    juce::String wantedDevice() const;
    bool isPlayingOn(const juce::String& deviceName) const;
    void connect();

    void audioDeviceIOCallbackWithContext(const float* const*, int, float* const* outputs, int outputCount,
                                          int frameCount, const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart(juce::AudioIODevice*) override;
    void audioDeviceStopped() override {}
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void timerCallback() override;

    SoundSource& source;
    std::unique_ptr<juce::AudioDeviceManager> devices;
    SoundChoice chosen;
    juce::String problem;
    RunningTotal dropouts;
    bool isOpen = false;
    int checksUntilRetry = 0;
    juce::AudioBuffer<float> stereo; // For devices that do not have two outputs.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SoundOutput)
};

} // namespace iconsequence
