#include "synth/mix/Mixer.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 44100;

/// Eight tracks that all hold the same sound, mixed into memory.
struct Desk {
    explicit Desk(int frameCount)
        : buffers(frameCount), silence(frameCount), left(frameCount), right(frameCount), frames(frameCount)
    {
    }

    /// The mix of eight copies of sound(frame).
    template <typename Sound>
    Levels mix(Sound sound)
    {
        const TrackBlocks tracks = buffers.blocks(frames);
        for (const StereoBlock& track : tracks)
            for (int frame = 0; frame < frames; ++frame)
                track.left[frame] = track.right[frame] = static_cast<float>(sound(frame));
        return mixer.mix(settings, tracks, silence.blocks(frames), {left, right});
    }

    Mixer mixer{sampleRate};
    TrackBuffers buffers;
    TrackBuffers silence;
    std::array<TrackSettings, trackCount> settings{};
    std::vector<float> left;
    std::vector<float> right;
    int frames;
};

double toneOf(int frame)
{
    return std::sin(2 * std::numbers::pi * 100 * frame / sampleRate);
}

float steepest(const std::vector<float>& sound)
{
    float most = 0;
    for (std::size_t frame = 1; frame < sound.size(); ++frame)
        most = std::max(most, std::abs(sound[frame] - sound[frame - 1]));
    return most;
}

} // namespace

TEST_CASE("the first sound has its full level at once")
{
    Desk desk(10);
    desk.mix([](int) { return 0.1; });
    CHECK(desk.left[0] == desk.left[9]);
    CHECK(desk.left[0] > 0.1f);
}

TEST_CASE("a track at volume 0 is not heard at all")
{
    Desk desk(10);
    desk.settings.fill({.volume = Volume{0}});
    desk.settings[3].volume = Volume{100};
    const Levels levels = desk.mix([](int) { return 0.5; });
    CHECK(levels.tracks[2] == 0.0f);
    CHECK(levels.tracks[3] == levels.left);
}

TEST_CASE("a moved fader is followed smoothly and exactly")
{
    Desk desk(2000);
    const auto steady = [](int) { return 0.2; };
    desk.mix(steady);
    const float before = desk.left.back();
    desk.settings.fill({.volume = Volume{0}});
    desk.mix(steady);
    CHECK(desk.left[0] < before);
    CHECK(desk.left[441] == doctest::Approx(before / 2).epsilon(0.01)); // Halfway through 20 ms.
    CHECK(steepest(desk.left) < before / 800);
    CHECK(desk.left.back() == 0.0f);
}

TEST_CASE("the mix never goes over full scale, however loud the tracks")
{
    Desk desk(44100);
    desk.settings.fill({.volume = Volume{100}});
    for (const double loudness : {1.0, 10.0, 1000.0}) {
        const Levels levels = desk.mix([&](int frame) { return loudness * toneOf(frame); });
        CHECK(levels.left <= Limiter::ceiling * 1.0001f);
        CHECK(levels.left > 0.9f);
    }
}

TEST_CASE("the limiter leaves a mix that fits alone, and lets go after a loud one")
{
    Desk desk(44100);
    const auto quiet = [](int frame) { return 0.1 * toneOf(frame); };
    desk.mix(quiet);
    const std::vector<float> untouched = desk.left;
    desk.mix([](int frame) { return 10 * toneOf(frame); });
    desk.mix(quiet);
    CHECK(desk.left[100] != untouched[100]);
    CHECK(desk.left.back() == untouched.back());
}

TEST_CASE("the limiter does not bend a steady loud tone")
{
    Desk desk(44100);
    desk.mix([](int frame) { return 2 * toneOf(frame); });
    const float factor = desk.left[22050 + 110] / static_cast<float>(toneOf(22050 + 110));
    for (int frame = 22050; frame < 44100; ++frame)
        REQUIRE(std::abs(desk.left[frame] - factor * static_cast<float>(toneOf(frame))) < 0.01f);
}
