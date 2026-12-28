// Plays a full song through this Mac's sound device, in silence, and reports what the device was given.
//
//   mac_sound_check [--seconds=<number>] [--buffer=<frames>] [--device=<name> | --unplug] [--overload]
//   mac_sound_check --last-moment [--buffer=<frames>] [--device=<name>]
//
// It uses the app's own engine and SoundOutput. What the engine makes is measured and then replaced by
// silence, so nothing is heard. It ends with 1 when a sound was late, missing or in the wrong place.
//
//   --unplug   After a third of the time, takes away the device it plays on, as when headphones are
//              pulled out. Gives it back after another third. The device is a pretend one that only this
//              program can see.
//   --overload Makes one block take twice the time it lasts, just before the end and before each change of
//              device. The check then ends with 0 only when every count shows exactly one dropout there.
//   --last-moment
//              Changes the buffer, and then the device, right after a dropout, before the app has read
//              its count again. The check then ends with 0 only when the app has all of them, once.

#include "SoundCheckResult.h"
#include "app.h"
#include "core/playback/Timing.h"
#include "mac/MacDropouts.h"
#include "tests/support/Songs.h"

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
    bool overload = false;
    bool lastMoment = false;
};

// Track 1 plays short notes with silence between them, which are easy to find in the output. The other
// eleven tracks play on every step, on the right side only, to give the processor real work.
Song busySong()
{
    Song song = songWithFourPatterns();
    song.tempo = Tempo{tempo};
    song.instruments = {Instrument{.name = "Click", .controls = {{"pan", -100.0}, {"release", 10.0}}},
                        Instrument{.name = "Busy", .controls = {{"pan", 100.0}, {"release", 2000.0}}}};
    for (int step = 0; step < stepCount; ++step) {
        auto& firstRow = song.patterns.front();
        if (step % stepsBetweenClicks == 0)
            firstRow.at({0, step}) = Note{.pitch = Pitch{84}};
        else
            firstRow.at({0, step}) = Stop{};
        for (int track = 1; track < trackCount; ++track)
            song.patterns.at(static_cast<size_t>(rowOf(track))).at(inPattern({track, step})) = Note{
                .pitch = Pitch{40 + 4 * track + step % 7}, .instrument = InstrumentNumber{2}, .glide = step % 4 == 3};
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

    void process(float* left, float* right, int frameCount, Clock::time_point askedFor) noexcept override
    {
        const auto began = secondsNow();
        const auto blockSeconds = frameCount / rate;
        if (blockBegan > 0)
            longestWait = std::max(longestWait.load(), (began - blockBegan) / blockSeconds);
        blockBegan = began;

        source.process(left, right, frameCount, askedFor);
        findStarts(left, frameCount);
        juce::FloatVectorOperations::clear(left, frameCount);
        juce::FloatVectorOperations::clear(right, frameCount);
        if (overloadNext.exchange(false)) {
            while (secondsNow() - began < overloadLength * blockSeconds) {
            }
            ++overloadsMade;
        }

        const auto load = (secondsNow() - began) / blockSeconds;
        busiest = std::max(busiest.load(), load);
        totalLoad = totalLoad + load;
        ++blocks;
        lateBlocks += load > 1 ? 1 : 0;
    }

    int delayFrames() const override { return source.delayFrames(); }

    Recording recording() const
    {
        // Read before the notes, so that none of them is missing. Later ones do not count.
        Recording copy{.frameCount = framesHeard};
        for (std::size_t note = 0; note < startCount && starts[note] < copy.frameCount; ++note)
            copy.noteStarts.push_back(starts[note]);
        return copy;
    }

    std::atomic<bool> overloadNext{false};
    std::atomic<double> overloadLength{2}; // In blocks.
    std::atomic<int> overloadsMade{0};
    std::atomic<double> rate{0};
    std::atomic<double> busiest{0};
    std::atomic<double> totalLoad{0};
    std::atomic<double> longestWait{0};
    std::atomic<int> blocks{0};
    std::atomic<int> lateBlocks{0};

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

    static constexpr std::size_t mostStarts = 100000;

    SoundSource& source;
    std::vector<std::int64_t> starts;
    std::atomic<std::size_t> startCount{0};
    std::atomic<std::int64_t> framesHeard{0};
    std::int64_t quietFrames = 0;
    double blockBegan = 0;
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

// The app's sound without its screens: a song, the engine and the device.
class Check {
public:
    explicit Check(const Options& chosen) : options(chosen)
    {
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
        const bool isGood = options.lastMoment ? runLastMoments()
                            : options.unplug   ? runWhileUnplugging()
                                               : runFor(options.seconds);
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

    bool runLastMoments()
    {
        const auto device = output.status().device;
        const auto buffer = output.status().bufferFrames;
        const SoundChoice now{.device = device, .bufferFrames = buffer};

        std::cout << "-- changing the buffer\n";
        const bool isGood = runLastMoments(now, {.device = device, .bufferFrames = 2 * buffer});

        std::cout << "-- changing the device\n";
        if (!headphones.plugIn())
            return complain("could not make the pretend headphones");
        wait(0.5); // Until JUCE has noticed them.
        return runLastMoments(now, {.device = PretendHeadphones::name, .bufferFrames = buffer}) && isGood;
    }

    // A block that is ready only just in time is a dropout for macOS alone. The app reads its count twice a
    // second, so after 0.1 seconds it has not read the new one yet.
    bool runLastMoments(const SoundChoice& now, const SoundChoice& other)
    {
        bool isGood = true;
        for (const double length : {2.0, 0.9995})
            for (const double secondsBefore : {0.7, 0.1})
                isGood = changeAfterDropouts(now, other, length, secondsBefore) && isGood;
        return isGood;
    }

    bool changeAfterDropouts(const SoundChoice& now, const SoundChoice& other, double length, double secondsBefore)
    {
        constexpr int changes = 6;
        int byMacOS = 0;
        output.checkDevices();
        const auto before = output.status().dropouts;
        for (int change = 0; change < changes; ++change) {
            macDropouts.follow();
            wait(secondsBefore);
            makeDropout(length);
            const auto& next = change % 2 == 0 ? other : now;
            output.open(next);
            if (output.status().device != next.device)
                return complain("the sound did not move to " + next.device);
            byMacOS += macDropouts.count();
        }
        output.checkDevices();
        const auto byApp = output.status().dropouts - before;
        std::cout << changes << " blocks of " << length << " times their length, " << secondsBefore
                  << " s after a change: " << byMacOS << " dropouts counted by macOS, " << byApp << " by the app\n";
        return byMacOS > 0 && byApp == byMacOS;
    }

    // The app cannot read its count in the meantime, because this keeps its thread busy.
    void makeDropout(double length)
    {
        const auto made = listener.overloadsMade.load();
        listener.overloadLength = length;
        listener.overloadNext = true;
        while (listener.overloadsMade == made)
            juce::Thread::sleep(1);
        juce::Thread::sleep(50); // macOS reports it a little later, and not at all once the sound has stopped.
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
        const Phase before = measure();
        wait(seconds);
        listener.overloadNext = options.overload;
        const auto blockSeconds = output.status().bufferMilliseconds / 1000;
        wait(0.1 + 4 * blockSeconds); // Until the last slow block has ended and all have counted it.

        const Phase now = measure();
        const Phase phase{.seconds = now.seconds - before.seconds,
                          .secondsPlayed = now.secondsPlayed - before.secondsPlayed,
                          .notes = now.notes,
                          .dropoutsMade = options.overload ? 1 : 0,
                          .lateBlocks = now.lateBlocks - before.lateBlocks,
                          .dropoutsByMacOS = now.dropoutsByMacOS, // Counts from follow().
                          .dropoutsByApp = now.dropoutsByApp - before.dropoutsByApp};
        report(phase);
        return output.status().isRunning() && phase.isGood();
    }

    // Everything since the start, at this moment.
    Phase measure()
    {
        output.checkDevices(); // The app itself counts only twice a second.
        const auto recording = listener.recording();
        const auto apart = framesPerStep(Tempo{tempo}, listener.rate) * stepsBetweenClicks;
        return {.seconds = secondsNow(),
                .secondsPlayed = static_cast<double>(recording.frameCount) / listener.rate,
                .notes = timeNotes(recording.noteStarts, recording.frameCount, apart),
                .lateBlocks = listener.lateBlocks,
                .dropoutsByMacOS = macDropouts.count(),
                .dropoutsByApp = output.status().dropouts};
    }

    void report(const Phase& phase) const
    {
        const auto status = output.status();
        std::cout << status.device << ": buffer " << status.bufferFrames << " ("
                  << juce::String(status.bufferMilliseconds, 1) << " ms), delay "
                  << juce::String(status.delayMilliseconds, 1) << " ms, " << status.sampleRate << " Hz\n"
                  << "Played " << juce::String(phase.secondsPlayed, 1) << " of " << juce::String(phase.seconds, 1)
                  << " s. Notes so far: " << phase.notes.found << " of " << phase.notes.expected << ", worst start "
                  << phase.notes.worstError << " frames from its place\n"
                  << "Dropouts: " << phase.dropoutsMade << " on purpose, " << phase.dropoutsByMacOS
                  << " counted by macOS, " << phase.dropoutsByApp << " by the app, " << phase.lateBlocks
                  << " blocks took too long\n";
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
    juce::PropertySet settings;
    ListeningVolume volume{settings};
    EngineSource engineSource{engine, volume};
    Listener listener{engineSource};
    PretendHeadphones headphones;
    MacDropouts macDropouts;
    SoundOutput output{listener, std::make_unique<Devices>()};
};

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
        else if (argument == "--unplug")
            options.unplug = true;
        else if (argument == "--overload")
            options.overload = true;
        else if (argument == "--last-moment")
            options.lastMoment = true;
        else
            return std::nullopt;
    }
    if (options.unplug && options.device.isNotEmpty()) // It would play on past the pretend headphones.
        return std::nullopt;
    if (options.lastMoment && (options.unplug || options.overload))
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
