#include "FakeDevices.h"

#include <doctest/doctest.h>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
// Counts up on the left and holds 0.5 on the right, so a gap or a repeat in the sound would show.
class CountingSource final : public SoundSource {
public:
    void prepare(double rate, int) override
    {
        sampleRate = rate;
        ++timesPrepared;
    }

    void process(float* left, float* right, int frameCount) noexcept override
    {
        for (int frame = 0; frame < frameCount; ++frame) {
            left[frame] = static_cast<float>(framesPlayed++);
            right[frame] = 0.5f;
        }
    }

    double sampleRate = 0;
    int timesPrepared = 0;
    int framesPlayed = 0;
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

    // Tells the app about changed devices. Its own check runs right away instead of on the message loop.
    void devicesChanged()
    {
        devices->type().devicesChanged();
        output->checkDevices();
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
    CHECK(studio.devices->device()->playBlock(480).getSample(0, 0) == 480.0f);

    SUBCASE("plugging them back in returns to them")
    {
        studio.computer.outputs = {"Speakers", "Headphones"};
        studio.devicesChanged();
        CHECK(studio.playingOn() == "Headphones");
        CHECK(studio.devices->device()->playBlock(480).getSample(0, 0) == 960.0f);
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

TEST_CASE("a device that is busy is reported and tried again")
{
    Studio studio;
    studio.computer.refusing = {"Speakers"};
    studio.output->open({});
    CHECK(studio.output->status().problem == "This device is busy");

    studio.computer.refusing = {};
    studio.output->checkDevices();
    CHECK(studio.playingOn() == "Speakers");
}

TEST_CASE("a device that stops by itself is started again")
{
    Studio studio;
    studio.output->open({});
    studio.devices->device()->stopByItself();
    CHECK_FALSE(studio.output->status().isRunning());

    studio.output->checkDevices();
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

TEST_CASE("one output gets both sides mixed, in blocks of any size")
{
    Studio studio;
    studio.computer.outputChannels = 1;
    studio.output->open({});

    const auto block = studio.devices->device()->playBlock(3000);
    for (const int frame : {0, 1023, 1024, 2999})
        CHECK(block.getSample(0, frame) == doctest::Approx((frame + 0.5) / 2));
}

TEST_CASE("the running total survives a count that starts again")
{
    RunningTotal total;
    total.update(3);
    total.update(5);
    total.update(0); // Another device
    total.update(2);
    CHECK(total.value() == 7);

    total.reset();
    CHECK(total.value() == 0);
    total.update(3);
    CHECK(total.value() == 1);
}

TEST_CASE("the choice of device is remembered")
{
    juce::PropertySet settings;
    CHECK(SoundChoice::load(settings) == SoundChoice{});

    const SoundChoice choice{.device = "Headphones", .bufferFrames = 128, .lowLatency = true};
    choice.save(settings);
    CHECK(SoundChoice::load(settings) == choice);
}
