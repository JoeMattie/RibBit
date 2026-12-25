#include "FakeDevices.h"

#include <doctest/doctest.h>

#include <atomic>
#include <cmath>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
constexpr int bufferFrames = 480; // 10 ms.

// A loud, low tone. It takes this many times as long to make as to play.
class LowTone final : public SoundSource {
public:
    static constexpr float loudness = 0.8f;
    static constexpr double radiansPerFrame = 0.01;

    void prepare(double rate, int) override { sampleRate = rate; }
    void process(float* left, float* right, int frameCount, Clock::time_point askedFor) noexcept override
    {
        ++blocks;
        for (int frame = 0; frame < frameCount; ++frame)
            left[frame] = right[frame] = loudness * static_cast<float>(std::sin(radiansPerFrame * framesPlayed++));

        const std::chrono::duration<double> toTake{timesTooSlow * frameCount / sampleRate};
        while (Clock::now() - askedFor < toTake) {
        }
    }

    std::atomic<double> timesTooSlow{0};
    std::atomic<int> blocks{0};
    double sampleRate = 0;
    int framesPlayed = 0;
};

float largestStepIn(const std::vector<float>& samples)
{
    float largest = 0;
    float before = 0;
    for (const auto sample : samples)
        largest = std::max(largest, std::abs(sample - std::exchange(before, sample)));
    return std::max(largest, std::abs(before)); // Nothing comes after the end.
}

struct Playing {
    FakeComputer computer;
    LowTone source;
    FakeDeviceManager* devices = nullptr;
    std::unique_ptr<SoundOutput> output;

    explicit Playing(double timesTooSlow = 0, bool playsSilentFrames = true, int extraDelayFrames = 0, int blocksLate = 0)
        : computer{.bufferSizes = {bufferFrames},
                   .extraDelayFrames = extraDelayFrames,
                   .playsByItself = true,
                   .blocksLate = blocksLate,
                   .playsSilentFrames = playsSilentFrames}
    {
        auto manager = std::make_unique<FakeDeviceManager>(computer);
        devices = manager.get();
        output = std::make_unique<SoundOutput>(source, std::move(manager));
        source.timesTooSlow = timesTooSlow;
        output->open({.device = "Speakers"});
        waitForBlocks(3);
    }

    void waitForBlocks(int count) const
    {
        const auto until = source.blocks.load() + count;
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds{5};
        while (source.blocks < until && std::chrono::steady_clock::now() < deadline)
            juce::Thread::sleep(1);
        REQUIRE(source.blocks >= until);
    }
};

// What the tone itself needs, and a fade of 5 ms on top.
const float largestStepWithoutClick =
    LowTone::loudness * (static_cast<float>(LowTone::radiansPerFrame) + 1.0f / (0.005f * 48000)) * 1.01f;
} // namespace

TEST_CASE("nothing clicks when the device changes or the app closes while a song plays")
{
    Playing song;
    for (const auto* device : {"Headphones", "Speakers", "Headphones"}) {
        song.output->open({.device = device});
        CHECK(song.output->status().device == device);
        song.waitForBlocks(3);
    }
    song.output.reset();

    CHECK(largestStepIn(song.computer.playedLeft) <= largestStepWithoutClick);
    CHECK(largestStepIn(song.computer.playedRight) <= largestStepWithoutClick);
    CHECK(*std::ranges::max_element(song.computer.playedLeft) == doctest::Approx(LowTone::loudness).epsilon(0.01));
    CHECK(*std::ranges::max_element(song.computer.playedRight) == doctest::Approx(LowTone::loudness).epsilon(0.01));
}

TEST_CASE("the device plays the whole fade before it is stopped")
{
    Playing song;
    song.output.reset();

    for (const auto* played : {&song.computer.playedLeft, &song.computer.playedRight}) {
        const auto lastSound = std::find_if(played->rbegin(), played->rend(), [](float sample) { return sample != 0; });
        CHECK(std::distance(played->rbegin(), lastSound) >= 2 * bufferFrames); // As much as the device holds.
    }
}

TEST_CASE("a device that reports no delay and plays two blocks late still gets the whole fade")
{
    // The device reports no delay, and holds two blocks before it plays them.
    Playing song{0, true, -2 * bufferFrames, 2};
    song.output.reset();

    for (const auto* played : {&song.computer.playedLeft, &song.computer.playedRight}) {
        const auto lastSound = std::find_if(played->rbegin(), played->rend(), [](float sample) { return sample != 0; });
        CHECK(std::distance(played->rbegin(), lastSound) >= bufferFrames / 2);
    }
}

TEST_CASE("a device that never plays the silence makes the change return at the limit")
{
    Playing song{0, false};
    const auto started = std::chrono::steady_clock::now();
    song.output->open({.device = "Headphones"});
    const auto elapsed = std::chrono::steady_clock::now() - started;

    CHECK(song.output->status().device == "Headphones");
    CHECK(elapsed >= std::chrono::milliseconds{150});
    CHECK(elapsed < std::chrono::seconds{1});
}

TEST_CASE("a device that is gone does not make the change wait")
{
    for (const bool removed : {true, false}) {
        CAPTURE(removed);
        Playing song{0, false};
        song.computer.outputs = {"Headphones"};
        if (removed)
            song.devices->type().scanForDevices();
        else
            song.devices->device()->stopByItself();

        const auto started = std::chrono::steady_clock::now();
        song.output->open({.device = "Headphones"});
        const auto elapsed = std::chrono::steady_clock::now() - started;

        CHECK(song.output->status().device == "Headphones");
        CHECK(elapsed < std::chrono::milliseconds{100});
    }
}

// Without a pause between two late blocks, whoever wants to stop the device can only get the lock by luck.
TEST_CASE("a sound thread that is always late does not hold up closing or another device")
{
    for (const double timesTooSlow : {1.5, 3.0}) {
        CAPTURE(timesTooSlow);
        Playing song{timesTooSlow};
        const auto blocksUntil = [&song](auto&& change) {
            const auto before = song.source.blocks.load();
            change();
            return song.source.blocks - before;
        };
        // The one that is being made, and the fade.
        const auto mostBlocks = 2;

        for (const auto* device : {"Headphones", "Speakers", "Headphones"}) {
            CHECK(blocksUntil([&] { song.output->open({.device = device}); }) <= mostBlocks + 1); // One on the next.
            song.waitForBlocks(2);
        }
        CHECK(blocksUntil([&] { song.output.reset(); }) <= mostBlocks);
    }
}

TEST_CASE("the song goes on where it was, because the device plays every block that the song made")
{
    Playing song;
    for (const auto* device : {"Headphones", "Speakers"}) {
        song.output->open({.device = device});
        song.waitForBlocks(2);
    }
    song.output.reset();

    const auto& played = song.computer.playedLeft;
    int blocksWithSound = 0;
    for (auto block = played.begin(); block != played.end(); block += bufferFrames)
        blocksWithSound += std::any_of(block, block + bufferFrames, [](float sample) { return sample != 0; }) ? 1 : 0;
    CHECK(blocksWithSound == song.source.blocks);
}
