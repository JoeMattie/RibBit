#pragma once

#include "OverloadWatch.h"
#include "SoundSource.h"

#if JUCE_MAC
#include "../mac/MacDropouts.h"
#endif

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
    Overload overload = Overload::none;
    double averageLoad = 0; // Over the last second. 1 when making the sound takes as long as playing it.

    bool isRunning() const { return device.isNotEmpty(); }
};

// Adds up a count that starts again with every device.
class RunningTotal {
public:
    void update(int countNow);
    void startAgainFrom(int countNow) { lastCount = countNow; }
    void reset() { total = 0; }
    int value() const { return total; }

private:
    int total = 0;
    int lastCount = 0;
};

// How often the sound came too late, from whoever can tell. -1 means that the system or the device keeps
// no count. The system's stands alone, because it has the late blocks in it.
int combinedDropouts(int bySystem, int byDevice, int lateBlocks);

#if defined(__EMSCRIPTEN__)
class SoundOutput final : public juce::ChangeBroadcaster {
public:
    explicit SoundOutput(SoundSource& input) : source(input) {}

    void prepare(double sampleRate, int frames);
    void render(float* channels, double latency, int underruns);
    double delaySeconds() const;
    SoundStatus status() const;
    void resetDropouts() { resetAt = total; }

    // The browser owns device selection and the hardware buffer.
    void open(const SoundChoice&) { sendChangeMessage(); }
    const SoundChoice& choice() const { return automatic; }
    juce::StringArray deviceNames() const { return {}; }
    juce::Array<int> bufferSizes() const { return {}; }
    bool hasLowLatencyMode() const { return false; }

private:
    SoundSource& source;
    const SoundChoice automatic{};
    double rate = 0;
    double deviceDelay = 0;
    int block = 0;
    int total = 0;
    int resetAt = 0;
};
#else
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

    // How long a sound takes from the engine to the listener's ears. 0 when no sound is running. The
    // engine's playhead runs ahead of what is heard by this much.
    // Cheap enough for every refresh of the screen, because it is the answer of the last checkDevices().
    double delaySeconds() const;

    juce::StringArray deviceNames() const;
    juce::Array<int> bufferSizes() const;
    bool hasLowLatencyMode() const;

    // Counts dropouts, measures the load and the delay, and starts sound again if it has stopped. Runs by
    // itself twice a second.
    void checkDevices();

private:
    juce::AudioIODeviceType* wantedType() const;
    juce::String wantedDevice() const;
    bool isPlayingOn(const juce::String& deviceName) const;
    void connect();
    void fadeOut();
    void connectIfNeeded();
    juce::AudioIODevice* playingDevice() const;
    void measureDelay();
    int systemDropouts() const;
    int dropoutsReportedBy(const juce::AudioIODevice*) const;
    void countDropouts();
    void watchOverload();
    void play(float* const* outputs, int outputCount, int frameCount, SoundSource::Clock::time_point askedFor);
    void applyVolume(float* const* outputs, int outputCount, int frameCount);

    void audioDeviceIOCallbackWithContext(const float* const*, int, float* const* outputs, int outputCount,
                                          int frameCount, const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart(juce::AudioIODevice*) override;
    void audioDeviceStopped() override;
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void timerCallback() override { checkDevices(); }

    SoundSource& source;
    std::unique_ptr<juce::AudioDeviceManager> devices;
    SoundChoice chosen;
    juce::String problem;
    juce::AudioProcessLoadMeasurer load; // Counts late blocks, for the device in use.
#if JUCE_MAC
    MacDropouts macDropouts;
#endif
    RunningTotal dropouts;
    int dropoutsWatched = 0;
    OverloadWatch overloadWatch;
    // The blocks since the last check. The sound thread adds to these.
    std::atomic<std::int64_t> nanosecondsTaken{0};
    std::atomic<std::int64_t> framesMade{0};
    double delayOfDevice = 0; // In seconds. Asking the device takes too long to do it at every refresh.
    double rateOfDevice = 0;
    // While this is true, the sound fades out and the source then rests. So the sound thread is on time again, however
    // slow the song is, and soon lets go of the locks that JUCE needs to stop a device.
    std::atomic<bool> isChangingDevice{false};
    std::atomic<int> silentFrames{0};        // Since the sound has faded out.
    juce::LinearSmoothedValue<float> volume; // For the sound thread. Each device starts at 0.
    bool isOpen = false;
    juce::String lastDevice; // The one in use, or the last one that was tried.
    int checksUntilRetry = 0;
    double sampleRate = 0;           // Of the device in use. Changes only while no sound is running.
    juce::AudioBuffer<float> stereo; // For devices that do not have two outputs.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SoundOutput)
};

#endif

} // namespace iconsequence
