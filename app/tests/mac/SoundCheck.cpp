// Plays a full song through this Mac's sound device, in silence, and reports what the device was given.
//
//   mac_sound_check [--device=<name>] [--buffer=<frames>] [--seconds=<number>] [--unplug] [--overload]
//
// It uses the app's own engine and SoundOutput. What the engine makes is measured and then replaced by
// silence, so nothing is heard. It ends with 1 when a sound was late, missing or in the wrong place.
//
//   --unplug   Halfway, takes away the device it plays on, as when headphones are pulled out, and gives
//              it back later. The device is a pretend one that only this program can see.
//   --overload Makes one block in a hundred take twice the time it lasts, to see which count notices.

#include "app.h"
#include "core/playback/Timing.h"
#include "mac/MacDropouts.h"

#include <CoreAudio/CoreAudio.h>
#include <mach/mach_time.h>
#include <sys/resource.h>

#include <array>
#include <atomic>
#include <cmath>
#include <functional>
#include <iostream>
#include <span>
#include <vector>

namespace iconsequence {
namespace {

constexpr int tempo = 120;
constexpr int stepsBetweenClicks = 2;
constexpr float startsAbove = 0.001f; // Louder than this after a silence is the start of a note.
constexpr double quietBefore = 0.02;  // Seconds.

struct Options {
    juce::String device;
    int bufferFrames = 0;
    double seconds = 60;
    bool unplug = false;
    bool overload = false;
};

// Track 1 plays short notes with silence between them, which are easy to find in the output. The other
// seven tracks play on every step, on the right side only, to give the processor real work.
Song busySong()
{
    Song song = makeNewSong();
    song.tempo = Tempo{tempo};
    song.instruments = {Instrument{.name = "Click", .controls = {{"pan", -100}, {"release", 10}}},
                        Instrument{.name = "Busy", .controls = {{"pan", 100}, {"release", 2000}}}};
    for (int step = 0; step < stepCount; ++step) {
        auto& pattern = song.patterns.front();
        if (step % stepsBetweenClicks == 0)
            pattern.at({0, step}) = Note{.pitch = Pitch{84}};
        else
            pattern.at({0, step}) = Stop{};
        for (int track = 1; track < trackCount; ++track)
            pattern.at({track, step}) = Note{
                .pitch = Pitch{40 + 5 * track + step % 7}, .instrument = InstrumentNumber{2}, .glide = step % 4 == 3};
    }
    return song;
}

double secondsNow()
{
    static const double secondsPerTick = [] {
        mach_timebase_info_data_t base{};
        mach_timebase_info(&base);
        return 1e-9 * base.numer / base.denom;
    }();
    return static_cast<double>(mach_absolute_time()) * secondsPerTick;
}

double processorSeconds()
{
    rusage used{};
    getrusage(RUSAGE_SELF, &used);
    const auto seconds = [](const timeval& time) { return static_cast<double>(time.tv_sec) + 1e-6 * time.tv_usec; };
    return seconds(used.ru_utime) + seconds(used.ru_stime);
}

// Sits between the engine and the device. The sound thread writes its notes, and the main thread may read
// them at any time. All memory is ready beforehand.
class Listener final : public SoundSource {
public:
    explicit Listener(SoundSource& sourceToHear) : source(sourceToHear), starts(mostStarts) {}

    void prepare(double newRate, int mostFrames) override
    {
        rate = newRate;
        source.prepare(newRate, mostFrames);
        blockBegan = 0; // The pause while the device changes is not a late block.
        startCount = 0;
        framesHeard = 0;
        quietFrames = 0;
    }

    void process(float* left, float* right, int frameCount) noexcept override
    {
        const auto began = secondsNow();
        const auto blockSeconds = frameCount / rate;
        if (blockBegan > 0)
            longestWait = std::max(longestWait.load(), (began - blockBegan) / blockSeconds);
        blockBegan = began;

        source.process(left, right, frameCount);
        findStarts(left, frameCount);
        juce::FloatVectorOperations::clear(left, frameCount);
        juce::FloatVectorOperations::clear(right, frameCount);
        if (makeOverloads && blocks % 100 == 99)
            while (secondsNow() - began < 2 * blockSeconds) {
            }

        const auto load = (secondsNow() - began) / blockSeconds;
        busiest = std::max(busiest.load(), load);
        totalLoad = totalLoad + load;
        ++blocks;
        lateBlocks += load > 1 ? 1 : 0;
    }

    /// Where notes began, in frames, since the device last started.
    std::span<const std::int64_t> noteStarts() const { return std::span(starts).first(startCount); }

    bool makeOverloads = false; // Set it before sound starts.
    std::atomic<double> rate{0};
    std::atomic<double> busiest{0};
    std::atomic<double> totalLoad{0};
    std::atomic<double> longestWait{0};
    std::atomic<std::int64_t> blocks{0};
    std::atomic<std::int64_t> lateBlocks{0};

private:
    void findStarts(const float* samples, int frameCount) noexcept
    {
        const auto quietFramesBefore = static_cast<std::int64_t>(quietBefore * rate);
        for (int frame = 0; frame < frameCount; ++frame) {
            const bool isQuiet = std::abs(samples[frame]) < startsAbove;
            if (!isQuiet && quietFrames > quietFramesBefore && startCount < mostStarts) {
                starts[startCount] = framesHeard + frame;
                ++startCount;
            }
            quietFrames = isQuiet ? quietFrames + 1 : 0;
        }
        framesHeard += frameCount;
    }

    static constexpr std::size_t mostStarts = 100000;

    SoundSource& source;
    std::vector<std::int64_t> starts;
    std::atomic<std::size_t> startCount{0};
    std::int64_t framesHeard = 0;
    std::int64_t quietFrames = 0;
    double blockBegan = 0;
};

// How far, in frames, the worst note start is from where the tempo puts it.
double worstTimingError(const Listener& listener)
{
    double worst = 0;
    const auto starts = listener.noteStarts();
    const auto apart = framesPerStep(Tempo{tempo}, listener.rate) * stepsBetweenClicks;
    for (std::size_t note = 1; note < starts.size(); ++note) {
        const auto expected = static_cast<double>(starts.front()) + apart * static_cast<double>(note);
        worst = std::max(worst, std::abs(static_cast<double>(starts[note]) - expected));
    }
    return worst;
}

// Headphones that come and go: a copy of a real device that no other program can see.
class PretendHeadphones {
public:
    static constexpr auto name = "Pretend headphones";

    ~PretendHeadphones() { pullOut(); }

    bool plugIn()
    {
        const auto realDevice = systemOutput();
        const auto uid = juce::String("org.iconsequence.check.") + juce::Uuid().toString();
        Owned real{copyUid(realDevice)};
        if (real.value == nullptr)
            return false;
        Owned ownName{juce::String(name).toCFString()};
        Owned ownUid{uid.toCFString()};

        const void* partKeys[]{CFSTR(kAudioSubDeviceUIDKey)};
        const void* partValues[]{real.value};
        Owned part{dictionary(partKeys, partValues, 1)};
        const void* partList[]{part.value};
        Owned parts{CFArrayCreate(nullptr, partList, 1, &kCFTypeArrayCallBacks)};

        const void* keys[]{CFSTR(kAudioAggregateDeviceNameKey), CFSTR(kAudioAggregateDeviceUIDKey),
                           CFSTR(kAudioAggregateDeviceIsPrivateKey), CFSTR(kAudioAggregateDeviceSubDeviceListKey)};
        const void* values[]{ownName.value, ownUid.value, kCFBooleanTrue, parts.value};
        Owned description{dictionary(keys, values, 4)};
        return AudioHardwareCreateAggregateDevice(static_cast<CFDictionaryRef>(description.value), &device) == noErr;
    }

    void pullOut()
    {
        if (device != kAudioObjectUnknown)
            AudioHardwareDestroyAggregateDevice(std::exchange(device, kAudioObjectUnknown));
    }

private:
    struct Owned {
        CFTypeRef value;
        ~Owned()
        {
            if (value != nullptr)
                CFRelease(value);
        }
    };

    static CFTypeRef dictionary(const void** keys, const void** values, CFIndex count)
    {
        return CFDictionaryCreate(nullptr, keys, values, count, &kCFTypeDictionaryKeyCallBacks,
                                  &kCFTypeDictionaryValueCallBacks);
    }

    static AudioObjectID systemOutput()
    {
        const AudioObjectPropertyAddress address{kAudioHardwarePropertyDefaultOutputDevice,
                                                 kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain};
        AudioObjectID found = kAudioObjectUnknown;
        UInt32 size = sizeof(found);
        AudioObjectGetPropertyData(kAudioObjectSystemObject, &address, 0, nullptr, &size, &found);
        return found;
    }

    static CFTypeRef copyUid(AudioObjectID of)
    {
        const AudioObjectPropertyAddress address{kAudioDevicePropertyDeviceUID, kAudioObjectPropertyScopeGlobal,
                                                 kAudioObjectPropertyElementMain};
        CFStringRef uid = nullptr;
        UInt32 size = sizeof(uid);
        AudioObjectGetPropertyData(of, &address, 0, nullptr, &size, &uid);
        return uid;
    }

    AudioObjectID device = kAudioObjectUnknown;
};

// The Mac's real devices, except that the pretend headphones count as the system's choice while they are
// there. macOS does the same with real ones, but doing it here would move everyone's sound.
class DeviceType final : public juce::AudioIODeviceType, private juce::AudioIODeviceType::Listener {
public:
    explicit DeviceType(std::unique_ptr<juce::AudioIODeviceType> realType)
        : AudioIODeviceType(realType->getTypeName()), real(std::move(realType))
    {
        real->addListener(this);
    }
    ~DeviceType() override { real->removeListener(this); }

    void scanForDevices() override { real->scanForDevices(); }
    juce::StringArray getDeviceNames(bool inputs) const override { return real->getDeviceNames(inputs); }
    int getDefaultDeviceIndex(bool forInput) const override
    {
        const auto pretend = forInput ? -1 : getDeviceNames(false).indexOf(PretendHeadphones::name);
        return pretend >= 0 ? pretend : real->getDefaultDeviceIndex(forInput);
    }
    int getIndexOfDevice(juce::AudioIODevice* device, bool asInput) const override
    {
        return real->getIndexOfDevice(device, asInput);
    }
    bool hasSeparateInputsAndOutputs() const override { return real->hasSeparateInputsAndOutputs(); }
    juce::AudioIODevice* createDevice(const juce::String& output, const juce::String& input) override
    {
        return real->createDevice(output, input);
    }

private:
    void audioDeviceListChanged() override { callDeviceChangeListeners(); }

    std::unique_ptr<juce::AudioIODeviceType> real;
};

class Devices final : public juce::AudioDeviceManager {
    void createAudioDeviceTypes(juce::OwnedArray<juce::AudioIODeviceType>& types) override
    {
        if (auto* real = juce::AudioIODeviceType::createAudioIODeviceType_CoreAudio())
            types.add(new DeviceType{std::unique_ptr<juce::AudioIODeviceType>(real)});
    }
};

// The app's sound without its screens: a song, the engine and the device.
class Check {
public:
    explicit Check(const Options& chosen) : options(chosen)
    {
        listener.makeOverloads = chosen.overload;
        const Song song = busySong();
        engine.setSong(std::make_shared<const Song>(song));
        engine.play(startOfSong(song));
    }

    bool run()
    {
        if (options.unplug && !headphones.plugIn())
            return complain("could not make the pretend headphones");
        output.open({.device = options.device, .bufferFrames = options.bufferFrames});
        if (!output.status().isRunning())
            return complain("no sound: " + output.status().problem);

        const auto processorBefore = processorSeconds();
        const auto began = secondsNow();
        const bool isGood = options.unplug ? runWhileUnplugging() : runFor(options.seconds);
        const auto share = 100 * (processorSeconds() - processorBefore) / (secondsNow() - began);
        std::cout << "Processor: " << juce::String(share, 2) << "% of one core, busiest block "
                  << juce::String(100 * listener.busiest, 1) << "% of its time, average "
                  << juce::String(100 * listener.totalLoad / static_cast<double>(listener.blocks.load()), 1) << "%\n";
        return isGood;
    }

private:
    bool runWhileUnplugging()
    {
        const auto part = options.seconds / 3;
        bool isGood = runFor(part);

        std::cout << "-- pulling the headphones out\n";
        const auto headphonesName = output.status().device;
        headphones.pullOut();
        isGood = waitForSoundOn([&](const auto& device) { return device != headphonesName; }) && runFor(part) && isGood;

        std::cout << "-- plugging them back in\n";
        isGood = headphones.plugIn() && isGood;
        return waitForSoundOn([&](const auto& device) { return device == headphonesName; }) && runFor(part) && isGood;
    }

    // Gives the app time to notice a change of device, as it would while a person listens.
    bool waitForSoundOn(const std::function<bool(const juce::String&)>& isWanted)
    {
        constexpr double longestGap = 3;
        const auto began = secondsNow();
        while (secondsNow() - began < longestGap) {
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.01, false);
            const auto status = output.status();
            if (status.isRunning() && isWanted(status.device)) {
                std::cout << "Sound went on after " << juce::String(secondsNow() - began, 2) << " s\n";
                return true;
            }
        }
        return complain("the sound did not move to the other device");
    }

    bool runFor(double seconds)
    {
        macDropouts.follow(output.status().device);
        if (macDropouts.count() < 0)
            return complain("cannot ask macOS about dropouts on this device");
        const auto dropoutsBefore = output.status().dropouts;
        const auto until = secondsNow() + seconds;
        while (secondsNow() < until)
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.1, false);

        const auto status = output.status();
        return report(status, status.dropouts - dropoutsBefore, macDropouts.count(), seconds);
    }

    bool report(const SoundStatus& status, int dropouts, int systemDropouts, double seconds)
    {
        const auto error = worstTimingError(listener);
        const auto notes = static_cast<int>(listener.noteStarts().size());
        const auto expected = juce::roundToInt(seconds * tempo * stepsPerBeat / (60.0 * stepsBetweenClicks));
        std::cout << status.device << ": buffer " << status.bufferFrames << " ("
                  << juce::String(status.bufferMilliseconds, 1) << " ms), delay "
                  << juce::String(status.delayMilliseconds, 1) << " ms, " << status.sampleRate << " Hz\n"
                  << "Notes: " << notes << " of about " << expected << ", worst start " << error
                  << " frames from its place\n"
                  << "Dropouts: " << systemDropouts << " counted by macOS, " << dropouts << " shown in the app, "
                  << listener.lateBlocks << " of " << listener.blocks << " blocks took too long, longest wait "
                  << juce::String(listener.longestWait, 2) << " blocks\n";
        return status.isRunning() && systemDropouts == 0 && dropouts == 0 && listener.lateBlocks == 0 && error <= 1 &&
               std::abs(notes - expected) <= 8;
    }

    static bool complain(const juce::String& problem)
    {
        std::cerr << problem << "\n";
        return false;
    }

    Options options;
    LiveEngine engine;
    EngineSource engineSource{engine};
    Listener listener{engineSource};
    PretendHeadphones headphones;
    MacDropouts macDropouts;
    SoundOutput output{listener, std::make_unique<Devices>()};
};

Options readOptions(const juce::StringArray& arguments)
{
    Options options;
    for (const auto& argument : arguments) {
        const auto value = argument.fromFirstOccurrenceOf("=", false, false);
        if (argument.startsWith("--device="))
            options.device = value;
        else if (argument.startsWith("--buffer="))
            options.bufferFrames = value.getIntValue();
        else if (argument.startsWith("--seconds="))
            options.seconds = value.getDoubleValue();
        else if (argument == "--unplug")
            options.unplug = true;
        else if (argument == "--overload")
            options.overload = true;
        else
            std::cerr << "Unknown option " << argument << "\n";
    }
    return options;
}

} // namespace
} // namespace iconsequence

int main(int argumentCount, char** arguments)
{
    const juce::ScopedJuceInitialiser_GUI juceIsReady;
    juce::StringArray list;
    for (int index = 1; index < argumentCount; ++index)
        list.add(juce::CharPointer_UTF8(arguments[index]));
    const bool isGood = iconsequence::Check(iconsequence::readOptions(list)).run();
    std::cout << (isGood ? "Good" : "NOT GOOD") << std::endl;
    return isGood ? 0 : 1;
}
