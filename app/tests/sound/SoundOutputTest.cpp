#include "FakeDevices.h"
#include "grid/LineMotion.h"

#include <doctest/doctest.h>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
constexpr int afterFade = 240; // Each device starts with 5 ms of it.

// Counts up on the left and holds 0.5 on the right, so a gap or a repeat in the sound would show.
class CountingSource final : public SoundSource {
public:
    void prepare(double rate, int) override
    {
        sampleRate = rate;
        ++timesPrepared;
    }

    void process(float* left, float* right, int frameCount, Clock::time_point) noexcept override
    {
        if (millisecondsPerBlock > 0)
            juce::Thread::sleep(millisecondsPerBlock);
        for (int frame = 0; frame < frameCount; ++frame) {
            left[frame] = static_cast<float>(framesPlayed++);
            right[frame] = 0.5f;
        }
    }

    int delayFrames() const override { return framesLate; }

    double sampleRate = 0;
    int framesLate = 0;
    int timesPrepared = 0;
    int framesPlayed = 0;
    int millisecondsPerBlock = 0;
};

struct Studio {
    FakeComputer computer;
    CountingSource source;
    FakeDeviceManager* devices;
    std::unique_ptr<SoundOutput> output;

    Studio()
    {
        auto manager = std::make_unique<FakeDeviceManager>(computer);
        devices = manager.get();
        output = std::make_unique<SoundOutput>(source, std::move(manager));
    }

    // Tells the app about changed devices, right away instead of on the message loop.
    void devicesChanged()
    {
        devices->type().devicesChanged();
        devices->dispatchPendingMessages();
    }

    // What the app does twice a second.
    void check(int times = 1)
    {
        for (; times > 0; --times)
            output->checkDevices();
    }

    // A block that takes far longer to make than to play.
    void playLateBlock()
    {
        source.millisecondsPerBlock = 5;
        devices->device()->playBlock(48);
        source.millisecondsPerBlock = 0;
    }

    juce::String playingOn() const { return output->status().device; }
};
} // namespace

TEST_CASE("sound starts on the system's own choice of device")
{
    Studio studio;
    studio.computer.systemDefault = 1;
    studio.output->open({});

    CHECK(studio.playingOn() == "Headphones");
    CHECK(studio.source.sampleRate == 48000);
    CHECK(studio.output->status().problem.isEmpty());
}

TEST_CASE("unplugging the headphones carries on through the speakers without losing a sample")
{
    Studio studio;
    studio.output->open({.device = "Headphones"});
    REQUIRE(studio.playingOn() == "Headphones");
    studio.devices->device()->playBlock(480);

    studio.computer.outputs = {"Speakers"};
    studio.devicesChanged();

    CHECK(studio.playingOn() == "Speakers");
    CHECK(studio.devices->device()->playBlock(480).getSample(0, afterFade) == 480.0f + afterFade);

    SUBCASE("plugging them back in returns to them")
    {
        studio.computer.outputs = {"Speakers", "Headphones"};
        studio.devicesChanged();
        CHECK(studio.playingOn() == "Headphones");
        CHECK(studio.devices->device()->playBlock(480).getSample(0, afterFade) == 960.0f + afterFade);
    }
}

TEST_CASE("without a choice, sound follows the system when its default changes")
{
    Studio studio;
    studio.output->open({});
    REQUIRE(studio.playingOn() == "Speakers");

    studio.computer.systemDefault = 1;
    studio.devicesChanged();
    CHECK(studio.playingOn() == "Headphones");
}

TEST_CASE("a chosen device is kept when the system default changes")
{
    Studio studio;
    studio.output->open({.device = "Speakers"});
    studio.computer.systemDefault = 1;
    studio.devicesChanged();
    CHECK(studio.playingOn() == "Speakers");
}

TEST_CASE("losing the only device says so, and sound returns with the device")
{
    Studio studio;
    studio.computer.outputs = {"Speakers"};
    studio.output->open({});
    studio.computer.outputs = {};
    studio.devicesChanged();

    CHECK_FALSE(studio.output->status().isRunning());
    CHECK(studio.output->status().problem == "No sound device found");
    CHECK(studio.output->delaySeconds() == 0);

    studio.computer.outputs = {"Speakers"};
    studio.devicesChanged();
    CHECK(studio.playingOn() == "Speakers");
    CHECK(studio.output->status().problem.isEmpty());
}

TEST_CASE("a computer without any sound device is not an error for the rest of the app")
{
    Studio studio;
    studio.computer.outputs = {};
    studio.output->open({});
    CHECK_FALSE(studio.output->status().isRunning());
    CHECK(studio.output->bufferSizes().isEmpty());
}

TEST_CASE("a device that is busy is reported and tried again every two seconds")
{
    Studio studio;
    studio.computer.refusing = {"Speakers"};
    studio.output->open({});
    CHECK(studio.output->status().problem == "This device is busy");
    CHECK(studio.computer.timesOpened == 1);

    // JUCE reports each failed try as a change. That must not start the next one.
    for (int message = 0; message < 20; ++message)
        studio.devices->dispatchPendingMessages();
    CHECK(studio.computer.timesOpened == 1);

    for (int second = 0; second < 6; ++second) {
        studio.check(2);
        studio.devices->dispatchPendingMessages();
    }
    CHECK(studio.computer.timesOpened == 1 + 6 / 2);

    studio.computer.refusing = {};
    studio.check(4);
    CHECK(studio.playingOn() == "Speakers");
    CHECK(studio.output->status().problem.isEmpty());
}

TEST_CASE("another device is tried at once when the chosen one is busy and disappears")
{
    Studio studio;
    studio.computer.refusing = {"Headphones"};
    studio.output->open({.device = "Headphones"});
    REQUIRE_FALSE(studio.output->status().isRunning());

    studio.computer.outputs = {"Speakers"};
    studio.devicesChanged();
    CHECK(studio.playingOn() == "Speakers");
}

TEST_CASE("a device that stops by itself is started again")
{
    Studio studio;
    studio.output->open({});
    studio.check();
    studio.devices->device()->stopByItself();
    CHECK_FALSE(studio.output->status().isRunning());

    studio.check(4);
    CHECK(studio.playingOn() == "Speakers");
}

TEST_CASE("checking devices that are fine changes nothing")
{
    Studio studio;
    studio.output->open({});
    const auto timesOpened = studio.computer.timesOpened;
    studio.devicesChanged();
    CHECK(studio.computer.timesOpened == timesOpened);
    CHECK(studio.source.timesPrepared == 1);
}

TEST_CASE("the status gives the buffer and the delay in milliseconds")
{
    Studio studio;
    studio.output->open({.bufferFrames = 480});
    const auto status = studio.output->status();
    CHECK(status.bufferFrames == 480);
    CHECK(status.bufferMilliseconds == doctest::Approx(10));
    CHECK(status.delayMilliseconds == doctest::Approx(20));
    CHECK(studio.output->delaySeconds() == doctest::Approx(0.020));
    CHECK(status.dropoutsAreEstimated);
}

TEST_CASE("the delay follows the device without asking it every time")
{
    Studio studio;
    studio.output->open({.bufferFrames = 480});
    studio.computer.timesAskedForDelay = 0;
    for (int refresh = 0; refresh < 60; ++refresh)
        CHECK(studio.output->delaySeconds() == doctest::Approx(0.020));
    CHECK(studio.computer.timesAskedForDelay == 0);

    studio.computer.extraDelayFrames = 4800;
    studio.check();
    CHECK(studio.output->delaySeconds() == doctest::Approx(0.120));

    studio.computer.extraDelayFrames = 9600;
    studio.devicesChanged();
    CHECK(studio.output->delaySeconds() == doctest::Approx(0.220));

    studio.output->open({.bufferFrames = 128});
    CHECK(studio.output->delaySeconds() == doctest::Approx(9856.0 / 48000));
}

TEST_CASE("the delay counts how late the source plays too")
{
    Studio studio;
    studio.source.framesLate = 96;
    studio.output->open({.bufferFrames = 480});
    CHECK(studio.output->delaySeconds() == doctest::Approx(0.022));
    CHECK(studio.output->status().delayMilliseconds == doctest::Approx(22));

    // A Maximizer on Master can come and go at any time.
    studio.source.framesLate = 240;
    CHECK(studio.output->delaySeconds() == doctest::Approx(0.025));
    CHECK(studio.output->status().delayMilliseconds == doctest::Approx(25));
    studio.source.framesLate = 0;
    CHECK(studio.output->delaySeconds() == doctest::Approx(0.020));

    LiveEngine engine;
    juce::PropertySet settings;
    ListeningVolume volume{settings};
    EngineSource engineSource{engine, volume};
    engineSource.prepare(48000, 480);
    CHECK(engineSource.delayFrames() == 96); // The limiter looks 2 ms ahead.
}

TEST_CASE("the line reaches a step at the moment when its note is heard")
{
    for (const double rate : {44100.0, 48000.0}) {
        CAPTURE(rate);
        Editor editor;
        auto song = editor.song();
        song.patterns[0].at({0, 1}) = Note{};
        REQUIRE(editor.open(song).ok());
        LiveEngine engine;
        engine.setSong(editor.snapshot());
        juce::PropertySet settings;
        ListeningVolume volume{settings};
        EngineSource source{engine, volume};

        FakeComputer computer;
        computer.sampleRate = rate;
        auto manager = std::make_unique<FakeDeviceManager>(computer);
        auto& devices = *manager;
        SoundOutput output{source, std::move(manager)};
        output.open({.bufferFrames = 480});
        const auto start = startOfSong(song);
        engine.play(start);
        const auto block = devices.device()->playBlock(static_cast<int>(rate / 4)); // The first two steps.

        int firstOfNote = 0;
        while (firstOfNote < block.getNumSamples() - 1 && juce::exactlyEqual(block.getSample(0, firstOfNote), 0.0f))
            ++firstOfNote;
        const std::chrono::duration<double> untilHeard{(devices.device()->getOutputLatencyInSamples() + firstOfNote) /
                                                       rate};
        const auto heardAt =
            engine.soundClock().began + std::chrono::duration_cast<LineMotion::Clock::duration>(untilHeard);

        LineMotion line;
        line.update(engine, heardAt, output.delaySeconds());
        const auto steps =
            line.stepsFromStart({.state = PlayState::playing, .position = start, .command = engine.commandsSent()});
        CHECK(std::abs(steps - 1) < 0.002); // A quarter of a millisecond. The limiter alone makes 2 ms.
    }
}

TEST_CASE("one output gets both sides mixed, in blocks of any size")
{
    Studio studio;
    studio.computer.outputChannels = 1;
    studio.output->open({});

    const auto block = studio.devices->device()->playBlock(3000);
    for (const int frame : {afterFade, 1023, 1024, 2999})
        CHECK(block.getSample(0, frame) == doctest::Approx((frame + 0.5) / 2));
}

TEST_CASE("the engine learns when the device asked for a block, also when it gets the block in pieces")
{
    for (const int outputChannels : {1, 2}) {
        CAPTURE(outputChannels);
        FakeComputer computer;
        computer.outputChannels = outputChannels;
        computer.bufferSizes = {4096}; // JUCE cuts up what is longer than this.
        Editor editor;
        LiveEngine engine;
        engine.setSong(editor.snapshot());
        juce::PropertySet settings;
        ListeningVolume volume{settings};
        EngineSource source{engine, volume};
        auto manager = std::make_unique<FakeDeviceManager>(computer);
        auto& devices = *manager;
        SoundOutput output{source, std::move(manager)};
        output.open({.bufferFrames = 4096});
        REQUIRE(output.status().bufferFrames == 4096);

        const auto before = LiveEngine::Clock::now();
        devices.device()->playBlock(4096);
        const auto after = LiveEngine::Clock::now();
        const auto clock = engine.soundClock();
        CHECK(clock.secondsMade == doctest::Approx(4096 / computer.sampleRate));
        CHECK((clock.began >= before - std::chrono::microseconds{1}));
        CHECK((clock.began <= after));
    }
}

TEST_CASE("a block that takes too long counts as a dropout")
{
    Studio studio;
    studio.computer.bufferSizes = {48000}; // JUCE cuts a block that is longer than this, and each piece has less time.
    studio.output->open({.bufferFrames = 48000});
    studio.devices->device()->playBlock(48000); // A whole second, so a slow computer is not late.
    studio.check();
    CHECK(studio.output->status().dropouts == 0);

    studio.playLateBlock();
    studio.check();
    CHECK(studio.output->status().dropouts == 1);
    studio.check();
    CHECK(studio.output->status().dropouts == 1);

    studio.output->resetDropouts();
    CHECK(studio.output->status().dropouts == 0);
}

TEST_CASE("dropouts on two devices between two checks are all counted")
{
    Studio studio;
    studio.output->open({.device = "Headphones"});
    studio.playLateBlock();

    SUBCASE("when the first device is unplugged")
    {
        studio.computer.outputs = {"Speakers"};
        studio.devicesChanged();
    }
    SUBCASE("when the person picks another device")
    {
        studio.output->open({.device = "Speakers"});
    }
    REQUIRE(studio.playingOn() == "Speakers");
    studio.playLateBlock();
    studio.check();
    CHECK(studio.output->status().dropouts == 2);
}

TEST_CASE("a device's own dropouts are added to the late blocks")
{
    Studio studio;
    studio.output->open({.device = "Headphones"});
    studio.devices->device()->ownDropouts = 3;
    CHECK_FALSE(studio.output->status().dropoutsAreEstimated);
    studio.playLateBlock();
    studio.check();
    CHECK(studio.output->status().dropouts == 4);

    studio.output->open({.device = "Speakers"});
    studio.check();
    CHECK(studio.output->status().dropouts == 4);
    studio.devices->device()->ownDropouts = 2;
    studio.check();
    CHECK(studio.output->status().dropouts == 6);
}

TEST_CASE("the system's own count of dropouts stands in for every other count")
{
    CHECK(combinedDropouts(-1, -1, 4) == 4);
    CHECK(combinedDropouts(-1, 3, 4) == 7);
    CHECK(combinedDropouts(0, 3, 4) == 0);
    CHECK(combinedDropouts(5, -1, 4) == 5);
}

TEST_CASE("the choice of device is remembered")
{
    juce::PropertySet settings;
    CHECK(SoundChoice::load(settings) == SoundChoice{});

    const SoundChoice choice{.device = "Headphones", .bufferFrames = 128, .lowLatency = true};
    choice.save(settings);
    CHECK(SoundChoice::load(settings) == choice);
}
