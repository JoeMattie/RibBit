// Plays a full song through this Mac's sound device, in silence, and reports what the device was given.
//
//   mac_sound_check [--seconds=<number>] [--buffer=<frames>] [--device=<name> | --unplug]
//                   [--overload=<seconds>,<seconds>...]
//
// It uses the app's own engine and SoundOutput. What the engine makes is measured and then replaced by
// silence, so nothing is heard. It ends with 1 when a sound was late, missing or in the wrong place.
//
//   --unplug   After a third of the time, takes away the device it plays on, as when headphones are
//              pulled out. Gives it back after another third. The device is a pretend one that only this
//              program can see.
//   --overload Makes one block take twice the time it lasts, at each of these times from the start. The
//              check then ends with 0 only when every count shows exactly these dropouts.

#include "NoteTiming.h"
#include "app.h"
#include "core/playback/Timing.h"
#include "mac/MacDropouts.h"

#include <CoreAudio/CoreAudio.h>
#include <mach/mach_time.h>
#include <sys/resource.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <iostream>
#include <limits>
#include <optional>
#include <utility>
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
    std::vector<double> overloads; // Seconds from the start, in order.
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

// What the engine played since it last started afresh.
struct Recording {
    std::vector<std::int64_t> noteStarts;
    std::int64_t frameCount = 0;
};

// Sits between the engine and the device. The sound thread writes its notes, and the main thread may read
// them at any time. All memory is ready beforehand.
class Listener final : public SoundSource {
public:
    explicit Listener(SoundSource& sourceToHear) : source(sourceToHear), starts(mostStarts) {}

    void prepare(double newRate, int mostFrames) override
    {
        source.prepare(newRate, mostFrames);
        blockBegan = 0; // The pause while the device changes is not a late block.
        if (!juce::exactlyEqual(rate.load(), newRate))
            startAfresh();
        rate = newRate;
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
        overloadWhenAsked(began, blockSeconds);

        const auto load = (secondsNow() - began) / blockSeconds;
        busiest = std::max(busiest.load(), load);
        totalLoad = totalLoad + load;
        ++blocks;
        lateBlocks += load > 1 ? 1 : 0;
    }

    Recording recording() const
    {
        // Read before the notes, so that none of them is missing. Later ones do not count.
        Recording copy{.frameCount = framesHeard};
        for (std::size_t note = 0; note < startCount && starts[note] < copy.frameCount; ++note)
            copy.noteStarts.push_back(starts[note]);
        return copy;
    }

    std::vector<double> overloads; // Seconds from the first block. Set it before sound starts.
    std::atomic<double> rate{0};
    std::atomic<double> busiest{0};
    std::atomic<double> totalLoad{0};
    std::atomic<double> longestWait{0};
    std::atomic<int> blocks{0};
    std::atomic<int> lateBlocks{0};
    std::atomic<int> overloadsMade{0};

private:
    // At a new rate the engine plays its step again from the beginning, out of silence. At the same rate
    // it goes on in the middle of a note, and the beat must not show that the device changed.
    void startAfresh()
    {
        startCount = 0;
        framesHeard = 0;
        quietFrames = std::numeric_limits<std::int32_t>::max();
    }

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

    void overloadWhenAsked(double blockStart, double blockSeconds) noexcept
    {
        if (firstBlock == 0)
            firstBlock = blockStart;
        const auto next = static_cast<std::size_t>(overloadsMade.load());
        if (next >= overloads.size() || blockStart - firstBlock < overloads[next])
            return;
        while (secondsNow() - blockStart < 2 * blockSeconds) {
        }
        ++overloadsMade;
    }

    static constexpr std::size_t mostStarts = 100000;

    SoundSource& source;
    std::vector<std::int64_t> starts;
    std::atomic<std::size_t> startCount{0};
    std::atomic<std::int64_t> framesHeard{0};
    std::int64_t quietFrames = 0;
    double blockBegan = 0;
    double firstBlock = 0;
};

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

// Dropouts, as each of those who can tell counts them.
struct Dropouts {
    int made = 0; // On purpose.
    int late = 0; // Blocks that took longer than they last.
    int macOS = 0;
    int app = 0;

    bool areOnlyThoseMade() const { return late == made && macOS == made && app == made; }
};

// The app's sound without its screens: a song, the engine and the device.
class Check {
public:
    explicit Check(const Options& chosen) : options(chosen)
    {
        listener.overloads = chosen.overloads;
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
        const auto wanted = options.unplug ? juce::String(PretendHeadphones::name) : options.device;
        if (wanted.isNotEmpty() && output.status().device != wanted)
            return complain("the sound is on " + output.status().device + " and not on " + wanted);

        const auto processorBefore = processorSeconds();
        const auto began = secondsNow();
        const bool isGood = options.unplug ? runWhileUnplugging() : runFor(options.seconds);
        const auto share = 100 * (processorSeconds() - processorBefore) / (secondsNow() - began);
        std::cout << "Processor: " << juce::String(share, 2) << "% of one core, busiest block "
                  << juce::String(100 * listener.busiest, 1) << "% of its time, average "
                  << juce::String(100 * listener.totalLoad / listener.blocks, 1) << "%, longest wait "
                  << juce::String(listener.longestWait, 2) << " blocks\n";
        return isGood;
    }

private:
    bool runWhileUnplugging()
    {
        const auto part = options.seconds / 3;
        bool isGood = runFor(part);

        std::cout << "-- pulling the headphones out\n";
        headphones.pullOut();
        isGood = waitForSound(false) && runFor(part) && isGood;

        std::cout << "-- plugging them back in\n";
        isGood = headphones.plugIn() && isGood;
        return waitForSound(true) && runFor(part) && isGood;
    }

    // Gives the app time to notice a change of device, as it would while a person listens.
    bool waitForSound(bool onHeadphones)
    {
        constexpr double longestGap = 3;
        const auto began = secondsNow();
        while (secondsNow() - began < longestGap) {
            wait(0.01);
            const auto status = output.status();
            if (status.isRunning() && (status.device == PretendHeadphones::name) == onHeadphones) {
                std::cout << "Sound went on after " << juce::String(secondsNow() - began, 2) << " s\n";
                return true;
            }
        }
        return complain("the sound did not move to the other device");
    }

    bool runFor(double seconds)
    {
        macDropouts.follow();
        const auto before = countDropouts();
        wait(seconds);
        constexpr double untilAllHaveCounted = 0.1; // A block that is late at the very end is reported after it.
        wait(untilAllHaveCounted);
        return report(before, countDropouts());
    }

    // All of them at this moment. The app itself looks only twice a second.
    Dropouts countDropouts()
    {
        output.checkDevices();
        return {.made = listener.overloadsMade,
                .late = listener.lateBlocks,
                .macOS = macDropouts.count(),
                .app = output.status().dropouts};
    }

    bool report(const Dropouts& before, const Dropouts& after)
    {
        const auto status = output.status();
        const Dropouts dropouts{.made = after.made - before.made,
                                .late = after.late - before.late,
                                .macOS = after.macOS - before.macOS,
                                .app = after.app - before.app};
        const auto recording = listener.recording();
        const auto notes = timeNotes(recording.noteStarts, recording.frameCount,
                                     framesPerStep(Tempo{tempo}, listener.rate) * stepsBetweenClicks);
        std::cout << status.device << ": buffer " << status.bufferFrames << " ("
                  << juce::String(status.bufferMilliseconds, 1) << " ms), delay "
                  << juce::String(status.delayMilliseconds, 1) << " ms, " << status.sampleRate << " Hz\n"
                  << "Notes so far: " << notes.found << " of " << notes.expected << ", worst start " << notes.worstError
                  << " frames from its place\n"
                  << "Dropouts: " << dropouts.macOS << " counted by macOS, " << dropouts.app
                  << " by the app's estimate, " << dropouts.late << " blocks took too long, " << dropouts.made
                  << " of them on purpose\n";
        if (before.macOS < 0 || after.macOS < 0)
            return complain("macOS could not count the dropouts");
        return status.isRunning() && notes.isGood() && dropouts.areOnlyThoseMade();
    }

    static void wait(double seconds)
    {
        const auto until = secondsNow() + seconds;
        while (secondsNow() < until)
            CFRunLoopRunInMode(kCFRunLoopDefaultMode, std::min(0.1, until - secondsNow()), false);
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

std::vector<double> readTimes(const juce::String& list)
{
    std::vector<double> times;
    for (const auto& time : juce::StringArray::fromTokens(list, ",", ""))
        times.push_back(time.getDoubleValue());
    return times;
}

// Nothing when they make no sense.
std::optional<Options> readOptions(const juce::StringArray& arguments)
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
        else if (argument.startsWith("--overload="))
            options.overloads = readTimes(value);
        else if (argument == "--unplug")
            options.unplug = true;
        else
            return std::nullopt;
    }
    if (options.unplug && options.device.isNotEmpty()) // It would play on past the pretend headphones.
        return std::nullopt;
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
    const auto options = iconsequence::readOptions(list);
    if (!options) {
        std::cerr << "Cannot use these options. The top of SoundCheck.cpp explains them." << std::endl;
        return 2;
    }
    const bool isGood = iconsequence::Check(*options).run();
    std::cout << (isGood ? "Good" : "NOT GOOD") << std::endl;
    return isGood ? 0 : 1;
}
