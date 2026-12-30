#include "synth/mix/OctaveUp.h"

#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <functional>
#include <numbers>
#include <random>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 48000;
using Echoes = std::array<float, 16>;

double energyOf(const Echoes& echoes)
{
    double sum = 0;
    for (const float value : echoes)
        sum += static_cast<double>(value) * value;
    return sum;
}

/// How strong a tone is in a sound that lasts for whole seconds.
double strengthOf(const std::vector<float>& sound, double hertz)
{
    std::complex<double> sum;
    for (std::size_t frame = 0; frame < sound.size(); ++frame)
        sum += static_cast<double>(sound[frame])
            * std::polar(1.0, -2 * std::numbers::pi * hertz * static_cast<double>(frame) / sampleRate);
    return 2 * std::abs(sum) / static_cast<double>(sound.size());
}

} // namespace

TEST_CASE("nothing gets louder when it rises, whatever the sound is")
{
    std::mt19937 dice(3);
    const auto random = [&dice] { return static_cast<float>(dice() % 2001) / 1000 - 1; };
    std::function<float(int, int)> soundAt;
    const auto signOf = [](int echo) { return echo % 4 < 2 ? 1.0f : -1.0f; }; // All of the left side rises then.
    SUBCASE("noise") { soundAt = [&](int, int) { return random(); }; }
    SUBCASE("the same noise in all echoes")
    {
        soundAt = [&, last = 0.0f](int, int echo) mutable {
            if (echo == 0)
                last = random();
            return signOf(echo) * last;
        };
    }
    SUBCASE("a low tone")
    {
        soundAt = [&](int frame, int echo) { return signOf(echo) * std::sin(0.01f * static_cast<float>(frame)); };
    }
    SUBCASE("a sound that never moves, on one half of the samples only")
    {
        soundAt = [&](int frame, int echo) { return frame % 2 == 0 ? signOf(echo) : 0.0f; };
    }
    OctaveUp octave(sampleRate);
    octave.follow({1}, 960);
    double in = 0, out = 0;
    for (int frame = 0; frame < 96000; ++frame) {
        Echoes now{};
        for (int echo = 0; echo < 16; ++echo)
            now[static_cast<std::size_t>(echo)] = soundAt(frame, echo);
        Echoes next = now;
        octave.addTo(next, now);
        in += energyOf(now);
        out += energyOf(next);
        if (frame % 100 == 0)
            CHECK(out <= in * 1.0001);
    }
    CHECK(out > 0.5 * in);
}

TEST_CASE("a tone comes back an octave higher, on both sides")
{
    OctaveUp octave(sampleRate);
    octave.follow({1}, 960);
    std::array<std::vector<float>, 2> sides;
    for (int frame = 0; frame < 3 * 48000; ++frame) {
        const float tone = std::sin(static_cast<float>(2 * std::numbers::pi * 440 * (frame % 1200) / sampleRate));
        Echoes now{};
        now[0] = now[1] = tone;
        Echoes next = now;
        octave.addTo(next, now);
        if (frame >= 48000)
            for (std::size_t side = 0; side < sides.size(); ++side)
                sides[side].push_back(next[side + 2]); // Nothing but what rises goes there.
    }
    for (const std::vector<float>& side : sides) {
        double near = 0;
        for (int beside = -14; beside <= 14; ++beside) // The fades of the readers make a tone a little wider.
            near += std::pow(strengthOf(side, 880 + beside / 2.0), 2);
        CHECK(near > 0);
        for (const double other : {220.0, 660.0, 1320.0})
            CHECK(std::pow(strengthOf(side, other), 2) < 0.01 * near);
    }
}

TEST_CASE("without a share nothing changes, and nothing is kept for later")
{
    OctaveUp octave(sampleRate);
    CHECK(octave.isOff());
    CHECK(octave.reach() == 0);
    Echoes loud{};
    loud.fill(1);
    loud[0] = loud[1] = 3;
    const auto run = [&](int frames, const Echoes& now) {
        double sum = 0;
        for (int frame = 0; frame < frames; ++frame) {
            Echoes next = now;
            octave.addTo(next, now);
            sum += energyOf(next) - energyOf(now);
        }
        return sum;
    };
    octave.follow({0.5f}, 960);
    run(20000, loud);
    CHECK_FALSE(octave.isOff());
    CHECK(octave.reach() > 7000);
    octave.follow({0}, 960);
    run(960, loud);
    CHECK(octave.isOff());
    octave.follow({0.5f}, 960);
    CHECK(run(20000, {}) == 0);
}
