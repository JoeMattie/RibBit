#include "core/playback/Timing.h"
#include "synth/mix/DelayEffect.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <random>
#include <span>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 48000;
constexpr int step = 6000; // At 120 beats per minute.

/// Lets nearly everything through, so that an echo is easy to compare with the sound.
constexpr HighCut wideOpen{HighCut::highest};

struct Echoes {
    std::vector<float> left;
    std::vector<float> right;
};

/// What comes back from the same sound on both sides, in blocks of this size.
Echoes echoesOf(
    DelayEffect& effect, const Delay& delay, std::vector<float> sound, double stepFrames = step, int block = 512)
{
    Echoes echoes{std::vector<float>(sound.size()), std::vector<float>(sound.size())};
    const StereoBlock in{sound, sound};
    const StereoBlock out{echoes.left, echoes.right};
    for (int done = 0; done < in.frames(); done += block) {
        const int frames = std::min(block, in.frames() - done);
        effect.follow(asHeard(delay), stepFrames);
        effect.addTo(out.part(done, frames), in.part(done, frames));
    }
    return echoes;
}

std::vector<float> click(int frames, float loudness = 1)
{
    std::vector<float> sound(static_cast<std::size_t>(frames));
    sound[0] = loudness;
    return sound;
}

std::vector<float> tone(double hertz, int frames, int soundingFrames)
{
    std::vector<float> sound(static_cast<std::size_t>(frames));
    for (int frame = 0; frame < soundingFrames; ++frame)
        sound[static_cast<std::size_t>(frame)] =
            static_cast<float>(std::sin(2 * std::numbers::pi * hertz * frame / sampleRate));
    return sound;
}

float loudest(std::span<const float> sound)
{
    float most = 0;
    for (const float sample : sound)
        most = std::max(most, std::abs(sample));
    return most;
}

/// The loudest sample in the step that begins this many steps after the sound.
float loudestInStep(const std::vector<float>& sound, int steps)
{
    return loudest(std::span(sound).subspan(static_cast<std::size_t>(steps) * step, step));
}

std::vector<int> stepsWithSound(const std::vector<float>& sound)
{
    std::vector<int> steps;
    for (int number = 0; number < static_cast<int>(sound.size()) / step; ++number)
        if (loudestInStep(sound, number) > 0.001f)
            steps.push_back(number);
    return steps;
}

} // namespace

TEST_CASE("the echoes come after the steps of each side, on the exact sample, and the sound itself does not come back")
{
    DelayEffect effect(sampleRate);
    const Echoes echoes =
        echoesOf(effect, {.left = EchoSteps{2}, .right = EchoSteps{3}, .highCut = wideOpen}, click(10 * step));
    CHECK(stepsWithSound(echoes.left) == std::vector{2, 4, 6, 8});
    CHECK(stepsWithSound(echoes.right) == std::vector{3, 6, 9});
    CHECK(echoes.left[2 * step - 1] == 0.0f);
    CHECK(echoes.left[2 * step] == loudestInStep(echoes.left, 2));
    CHECK(echoes.right[3 * step - 1] == 0.0f);
    CHECK(echoes.right[3 * step] == loudestInStep(echoes.right, 3));
}

TEST_CASE("the first echo has the volume of the delay, and Repeats is what is left of it in each next one")
{
    const Delay delay{.left = EchoSteps{1},
        .right = EchoSteps{1},
        .repeats = Repeats{50},
        .highCut = wideOpen,
        .volume = Volume{80}};
    DelayEffect effect(sampleRate);
    const Echoes echoes = echoesOf(effect, delay, tone(200, 5 * step, step / 2));
    CHECK(loudestInStep(echoes.left, 1) == doctest::Approx(0.8).epsilon(0.01));
    CHECK(loudestInStep(echoes.left, 2) == doctest::Approx(0.4).epsilon(0.01));
    CHECK(loudestInStep(echoes.left, 3) == doctest::Approx(0.2).epsilon(0.01));

    Delay single = delay;
    single.repeats = Repeats{0};
    DelayEffect other(sampleRate);
    CHECK(stepsWithSound(echoesOf(other, single, click(10 * step)).left) == std::vector{1});
}

TEST_CASE("High cut takes more of the high tones away with every echo, and hardly any of the low ones")
{
    const Delay delay{.left = EchoSteps{1}, .repeats = Repeats{90}, .highCut = HighCut{2000}, .volume = Volume{100}};
    const auto leftOf = [&](double hertz) {
        DelayEffect effect(sampleRate);
        const auto echoes = echoesOf(effect, delay, tone(hertz, 4 * step, step / 2)).left;
        // Not from the start of the tone, which is louder for a moment.
        const auto held = [&](int steps) {
            return loudest(std::span(echoes).subspan(static_cast<std::size_t>(steps) * step + 1000, 1000));
        };
        return std::pair(held(1), held(2) / held(1));
    };
    const auto [low, lowNext] = leftOf(100);
    CHECK(low > 0.98f);
    CHECK(lowNext > 0.88f);
    const auto [high, highNext] = leftOf(8000);
    CHECK(high < 0.26f);
    CHECK(highNext < 0.26f);
    CHECK(leftOf(2000).first == doctest::Approx(0.71).epsilon(0.01)); // 3 dB less, as with every such filter.
}

TEST_CASE("with Ping-pong each echo is on the other side, and as loud as Repeats makes it")
{
    const Delay delay{.left = EchoSteps{3},
        .right = EchoSteps{5},
        .repeats = Repeats{50},
        .highCut = wideOpen,
        .volume = Volume{80},
        .pingPong = true};
    DelayEffect effect(sampleRate);
    const Echoes echoes = echoesOf(effect, delay, tone(200, 22 * step, step / 2));
    CHECK(stepsWithSound(echoes.left) == std::vector{3, 11, 19});
    CHECK(stepsWithSound(echoes.right) == std::vector{8, 16});
    CHECK(loudestInStep(echoes.left, 3) == doctest::Approx(0.8).epsilon(0.01));
    CHECK(loudestInStep(echoes.right, 8) == doctest::Approx(0.4).epsilon(0.01));
    CHECK(loudestInStep(echoes.left, 11) == doctest::Approx(0.2).epsilon(0.01));
    CHECK(loudestInStep(echoes.right, 16) == doctest::Approx(0.1).epsilon(0.02));
}

TEST_CASE("Ping-pong takes in both sides of the sound")
{
    const Delay delay{.left = EchoSteps{1}, .right = EchoSteps{1}, .highCut = wideOpen, .pingPong = true};
    const auto firstEcho = [&](std::vector<float> left, std::vector<float> right) {
        DelayEffect effect(sampleRate);
        Echoes echoes{std::vector<float>(left.size()), std::vector<float>(left.size())};
        effect.follow(asHeard(delay), step);
        effect.addTo({echoes.left, echoes.right}, {left, right});
        return loudestInStep(echoes.left, 1);
    };
    const std::vector<float> sound = tone(200, 2 * step, step / 2);
    const std::vector<float> nothing(sound.size());
    CHECK(firstEcho(sound, nothing) == doctest::Approx(firstEcho(sound, sound) / 2));
    CHECK(firstEcho(nothing, sound) == doctest::Approx(firstEcho(sound, sound) / 2));
}

TEST_CASE("echoes on their way when Ping-pong comes on go on from their side")
{
    Delay delay{.left = EchoSteps{2}, .right = EchoSteps{3}, .highCut = wideOpen};
    DelayEffect effect(sampleRate);
    echoesOf(effect, delay, click(step));
    delay.pingPong = true;
    const Echoes echoes = echoesOf(effect, delay, std::vector<float>(8 * step));
    CHECK(stepsWithSound(echoes.left) == std::vector{1, 4, 6}); // From left to right after 3, and back after 2.
    CHECK(stepsWithSound(echoes.right) == std::vector{2, 4, 7});
}

TEST_CASE("with Ping-pong, Repeats that jumps up from 0% comes to the silent side without a step in its sound")
{
    Delay delay{.left = EchoSteps{1},
        .right = EchoSteps{1},
        .repeats = Repeats{0},
        .highCut = wideOpen,
        .volume = Volume{100},
        .pingPong = true};
    DelayEffect effect(sampleRate);
    const std::vector<float> steady(2 * step, 0.5f);
    CHECK(loudest(echoesOf(effect, delay, steady).right) == 0);
    delay.repeats = Repeats{60};
    const std::vector<float> right = echoesOf(effect, delay, steady).right;
    CHECK(right[step - 1] == 0);
    CHECK(right.back() == doctest::Approx(0.3));
    float steepest = 0;
    for (std::size_t frame = 1; frame < right.size(); ++frame)
        steepest = std::max(steepest, std::abs(right[frame] - right[frame - 1]));
    CHECK(steepest < 0.001f); // In 20 ms, each frame gets 0.0003 louder.
}

constexpr Delay onOldTape{.left = EchoSteps{1},
    .right = EchoSteps{1},
    .repeats = Repeats{0},
    .highCut = wideOpen,
    .volume = Volume{100},
    .tape = TapeAmount{100}};

TEST_CASE("Tape lets the pitch of the echoes go up and down, by less than half a semitone")
{
    const auto pitches = [](const Delay& delay) {
        DelayEffect effect(sampleRate);
        const auto echoes = echoesOf(effect, delay, tone(1000, 80 * step, 80 * step)).left;
        std::vector<double> found; // In each twentieth of a second.
        for (int from = 2 * step; from + 2400 < 80 * step; from += 2400) {
            std::vector<double> ups;
            for (int frame = from; frame < from + 2400; ++frame) {
                const float now = echoes[static_cast<std::size_t>(frame)];
                const float next = echoes[static_cast<std::size_t>(frame) + 1];
                if (now < 0 && next >= 0)
                    ups.push_back(static_cast<double>(frame) + static_cast<double>(now / (now - next)));
            }
            found.push_back(sampleRate * static_cast<double>(ups.size() - 1) / (ups.back() - ups.front()));
        }
        const auto [lowest, highest] = std::ranges::minmax(found);
        return std::pair(lowest, highest);
    };
    const auto [low, high] = pitches(onOldTape);
    CHECK(low > 970);
    CHECK(low < 990);
    CHECK(high > 1008);
    CHECK(high < 1030);
    Delay little = onOldTape;
    little.tape = TapeAmount{20};
    const auto [lower, higher] = pitches(little);
    CHECK(lower > 995);
    CHECK(higher < 1005);
    Delay without = onOldTape;
    without.tape = TapeAmount{0};
    CHECK(pitches(without).first == doctest::Approx(1000).epsilon(0.0001));
}

TEST_CASE("Tape makes loud peaks rounder with each round, and leaves soft ones as they are")
{
    Delay delay = onOldTape;
    delay.repeats = Repeats{90};
    const auto shareOf = [&](float loudness, int steps) {
        std::vector<float> sound = tone(200, 5 * step, step / 2);
        for (float& sample : sound)
            sample *= loudness;
        DelayEffect effect(sampleRate);
        return loudestInStep(echoesOf(effect, delay, sound).left, steps) / loudness;
    };
    CHECK(shareOf(0.01f, 1) == doctest::Approx(1).epsilon(0.01));
    CHECK(shareOf(0.01f, 3) == doctest::Approx(0.81).epsilon(0.02));
    CHECK(shareOf(0.4f, 1) == doctest::Approx(0.71).epsilon(0.02));
    CHECK(shareOf(0.4f, 2) < 0.92f * 0.9f * shareOf(0.4f, 1));
}

TEST_CASE("on the oldest tape with the highest Repeats, the echoes stay on their steps and die away")
{
    Delay delay = onOldTape;
    delay.repeats = Repeats{Repeats::highest};
    SUBCASE("each side by itself") {}
    SUBCASE("with Ping-pong") { delay.pingPong = true; }
    DelayEffect effect(sampleRate);
    const std::vector<float> echoes = echoesOf(effect, delay, tone(500, 40 * step, step / 4)).left;
    const int apart = delay.pingPong ? 2 : 1;
    float before = 1;
    for (int steps = 1; steps < 39; steps += apart) {
        CAPTURE(steps);
        const auto around = std::span(echoes).subspan(static_cast<std::size_t>(steps * step - step / 4), step);
        const float loud = loudest(around);
        CHECK(loud < before);
        before = loud;
        const auto start = std::ranges::find_if(around, [&](float sample) { return std::abs(sample) > loud / 4; });
        CHECK(std::abs(start - around.begin() - step / 4) < step / 10); // Of a step of 125 ms.
    }
    int secondsToSilence = 0;
    while (!effect.isSilent() && secondsToSilence < 60) {
        echoesOf(effect, delay, std::vector<float>(48000));
        ++secondsToSilence;
    }
    CHECK(secondsToSilence < 20);
}

TEST_CASE("each sound after a silence wobbles in the same way")
{
    DelayEffect effect(sampleRate);
    const auto play = [&] { return echoesOf(effect, onOldTape, tone(500, 6 * step, step / 2)).left; };
    const std::vector<float> first = play();
    REQUIRE(effect.isSilent());
    echoesOf(effect, onOldTape, std::vector<float>(777));
    CHECK(play() == first);
}

TEST_CASE("the highest Repeats with a loud sound that never ends stays within bounds, and dies away after it")
{
    Delay delay{.left = EchoSteps{1},
        .right = EchoSteps{1},
        .repeats = Repeats{Repeats::highest},
        .highCut = wideOpen,
        .volume = Volume{100}};
    float highest = 10; // 1 + 0.9 + 0.81 and so on.
    SUBCASE("each side by itself") {}
    SUBCASE("with Ping-pong")
    {
        delay.pingPong = true;
        highest = 5.263f; // Every other one of them.
    }
    DelayEffect effect(sampleRate);
    float most = 0;
    for (int second = 0; second < 60; ++second)
        most = std::max(most, loudest(echoesOf(effect, delay, std::vector<float>(48000, 1.0f)).left));
    CHECK(most > 0.99f * highest);
    CHECK(most <= 1.001f * highest);

    int secondsToSilence = 0;
    while (!effect.isSilent() && secondsToSilence < 60) {
        echoesOf(effect, delay, std::vector<float>(48000));
        ++secondsToSilence;
    }
    CHECK(secondsToSilence > 10);
    CHECK(secondsToSilence < 30); // 100 dB down takes 110 echoes of 125 ms, and some more from ten times full scale.
}

TEST_CASE("it is silent once the last echo is over, and not in the gap before an echo")
{
    const Delay delay{.left = EchoSteps{2}, .right = EchoSteps{4}, .repeats = Repeats{0}, .highCut = wideOpen};
    DelayEffect effect(sampleRate);
    CHECK(effect.isSilent());
    echoesOf(effect, delay, click(3 * step));
    CHECK_FALSE(effect.isSilent());
    echoesOf(effect, delay, std::vector<float>(step + 100));
    CHECK(effect.isSilent());
    CHECK(loudest(echoesOf(effect, delay, std::vector<float>(20 * step)).right) == 0.0f);

    echoesOf(effect, delay, click(step));
    effect.clear();
    CHECK(effect.isSilent());
    CHECK(loudest(echoesOf(effect, delay, std::vector<float>(20 * step)).left) == 0.0f);
}

TEST_CASE("the longest time at the slowest tempo fits at half speed, too, at every sample rate")
{
    const Delay longest{.left = EchoSteps{16}, .right = EchoSteps{16}, .repeats = Repeats{0}, .highCut = wideOpen};
    for (const double rate : {44100.0, 48000.0, 96000.0, 192000.0}) {
        CAPTURE(rate);
        DelayEffect effect(rate);
        const int due = static_cast<int>(12 * rate);
        const auto echoes = echoesOf(effect, longest, click(due + 100), 0.75 * rate).left;
        CHECK(loudest(std::span(echoes).first(static_cast<std::size_t>(due))) == 0.0f);
        CHECK(echoes[static_cast<std::size_t>(due)] > 0.1f);
    }
}

TEST_CASE("an echo after a part of a step comes on its exact sample, at any tempo and on each side")
{
    struct Fraction {
        int above, below;
    };
    const std::vector<Fraction> all{
        {1, 4}, {1, 3}, {1, 2}, {2, 3}, {3, 4}, {1, 1}, {4, 3}, {3, 2}, {2, 1}, {8, 3}, {3, 1}, {16, 1}};
    for (const int rate : {44100, 48000})
        for (const int tempo : {60, 120, 137})
            for (std::size_t number = 0; number < all.size(); ++number) {
                const Fraction left = all[number], right = all[(number + 1) % all.size()];
                CAPTURE(rate);
                CAPTURE(tempo);
                CAPTURE(number);
                // A step is a quarter of a beat. In whole numbers alone, with a half rounded up.
                const auto framesOf = [&](const Fraction& steps) {
                    const std::int64_t above = std::int64_t{60} * rate * steps.above, below = 4 * tempo * steps.below;
                    return static_cast<std::size_t>((2 * above + below) / (2 * below));
                };
                const Delay delay{.left = EchoSteps{left.above, left.below},
                    .right = EchoSteps{right.above, right.below},
                    .repeats = Repeats{0},
                    .highCut = wideOpen,
                    .volume = Volume{100}};
                DelayEffect effect(rate);
                const auto frames = static_cast<int>(std::max(framesOf(left), framesOf(right))) + 100;
                const Echoes echoes = echoesOf(effect, delay, click(frames), framesPerStep(Tempo{tempo}, rate));
                const auto firstSound = [](const std::vector<float>& sound) {
                    const auto isSound = [](float sample) { return sample != 0; };
                    return static_cast<std::size_t>(std::ranges::find_if(sound, isSound) - sound.begin());
                };
                CHECK(firstSound(echoes.left) == framesOf(left));
                CHECK(firstSound(echoes.right) == framesOf(right));
            }
}

TEST_CASE("another tempo moves the echoes that are still to come, without a jump in the sound")
{
    const Delay delay{.left = EchoSteps{1}, .repeats = Repeats{80}, .highCut = wideOpen, .volume = Volume{100}};
    DelayEffect effect(sampleRate);
    const std::vector<float> steady = tone(100, 4 * step, 4 * step);
    echoesOf(effect, delay, steady);
    const auto slower = echoesOf(effect, delay, steady, 1.5 * step).left;
    float steepest = 0;
    for (std::size_t frame = 1; frame < slower.size(); ++frame)
        steepest = std::max(steepest, std::abs(slower[frame] - slower[frame - 1]));
    CHECK(loudest(slower) > 0.3f);
    CHECK(steepest < 0.05f);

    DelayEffect quiet(sampleRate);
    echoesOf(quiet, delay, click(step / 2));
    CHECK(stepsWithSound(echoesOf(quiet, delay, std::vector<float>(3 * step), 2 * step).left).front() == 1);
}

TEST_CASE("a Volume that automation slides is never later than one of its values")
{
    HeardDelay delay = asHeard(Delay{.left = EchoSteps{1}, .repeats = Repeats{0}, .highCut = wideOpen});
    DelayEffect effect(sampleRate);
    std::vector<float> sound(framesPerSlide, 1.0f);
    constexpr int pieces = 200;
    float furthest = 0;
    for (int piece = -pieces; piece < pieces; ++piece) { // The echo begins during the first half.
        const float way = static_cast<float>(std::max(0, piece)) / pieces;
        delay.volume = {100 * (1 - way), true};
        std::vector<float> left(sound.size());
        std::vector<float> right(sound.size());
        effect.follow(delay, step);
        effect.addTo({left, right}, {sound, sound});
        if (piece >= 0)
            furthest = std::max(furthest, std::abs(left.back() - (1 - way)));
    }
    CHECK(furthest < 0.0001f);
}

TEST_CASE("blocks of any size give the same echoes, also when the settings change")
{
    std::mt19937 dice(1);
    std::vector<float> sound(3 * step);
    for (float& sample : sound)
        sample = static_cast<float>(dice() % 2001) / 1000 - 1;
    const Delay first{.left = EchoSteps{1}, .right = EchoSteps{2}, .repeats = Repeats{70}};
    const Delay second{.left = EchoSteps{2},
        .right = EchoSteps{1},
        .repeats = Repeats{20},
        .highCut = HighCut{900},
        .volume = Volume{30}};
    Delay crossing = first;
    crossing.pingPong = true;
    Delay onTape = crossing;
    onTape.tape = TapeAmount{70};
    const auto inBlocksOf = [&](int block) {
        DelayEffect effect(sampleRate);
        std::vector<float> all;
        for (const Delay& delay : {first, second, first, crossing, onTape, second, onTape}) {
            const Echoes echoes = echoesOf(effect, delay, sound, step, block);
            all.insert(all.end(), echoes.left.begin(), echoes.left.end());
            all.insert(all.end(), echoes.right.begin(), echoes.right.end());
        }
        return all;
    };
    const auto whole = inBlocksOf(3 * step);
    CHECK(loudest(whole) > 0.1f);
    for (const int block : {1, 77, 512})
        CHECK(inBlocksOf(block) == whole);
}
