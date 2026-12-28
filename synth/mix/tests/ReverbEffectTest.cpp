#include "synth/mix/ReverbEffect.h"

#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <random>
#include <span>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 48000;

/// As loud as the sound itself, and no tones are taken away.
constexpr Reverb plain{.gap = ReverbGap{0},
    .lowCut = LowCut{LowCut::lowest},
    .highCut = HighCut{HighCut::highest},
    .volume = Volume{100}};

struct Sound {
    explicit Sound(std::size_t frames) : left(frames), right(frames) {}

    void append(const Sound& more)
    {
        left.insert(left.end(), more.left.begin(), more.left.end());
        right.insert(right.end(), more.right.begin(), more.right.end());
    }

    std::vector<float> left;
    std::vector<float> right;
};

std::size_t framesIn(double seconds)
{
    return static_cast<std::size_t>(std::lround(seconds * sampleRate));
}

Sound silent(double seconds)
{
    return Sound(framesIn(seconds));
}

Sound tone(double hertz, double seconds, float loudness = 1)
{
    Sound sound(framesIn(seconds));
    for (std::size_t frame = 0; frame < sound.left.size(); ++frame)
        sound.left[frame] = sound.right[frame] = loudness
            * static_cast<float>(std::sin(2 * std::numbers::pi * hertz * static_cast<double>(frame) / sampleRate));
    return sound;
}

/// The same on both sides. Its samples lie between -1 and 1.
Sound noise(double seconds)
{
    std::mt19937 dice(1);
    Sound sound(framesIn(seconds));
    for (std::size_t frame = 0; frame < sound.left.size(); ++frame)
        sound.left[frame] = sound.right[frame] = static_cast<float>(dice() % 2001) / 1000 - 1;
    return sound;
}

/// What comes back from this sound, in blocks of this size.
Sound reverbOf(ReverbEffect& effect, const Reverb& reverb, Sound sound, int block = 512)
{
    Sound heard(sound.left.size());
    const StereoBlock in{sound.left, sound.right};
    const StereoBlock out{heard.left, heard.right};
    for (int done = 0; done < in.frames(); done += block) {
        const int frames = std::min(block, in.frames() - done);
        effect.follow(reverb);
        effect.addTo(out.part(done, frames), in.part(done, frames));
    }
    return heard;
}

Sound reverbOf(const Reverb& reverb, Sound sound)
{
    ReverbEffect effect(sampleRate);
    return reverbOf(effect, reverb, std::move(sound));
}

float loudest(std::span<const float> sound)
{
    float most = 0;
    for (const float sample : sound)
        most = std::max(most, std::abs(sample));
    return most;
}

float loudest(const Sound& sound)
{
    return std::max(loudest(sound.left), loudest(sound.right));
}

float steepest(std::span<const float> sound)
{
    float most = 0;
    for (std::size_t frame = 1; frame < sound.size(); ++frame)
        most = std::max(most, std::abs(sound[frame] - sound[frame - 1]));
    return most;
}

std::span<const float> between(const std::vector<float>& sound, double from, double to)
{
    return std::span(sound).subspan(framesIn(from), framesIn(to) - framesIn(from));
}

/// The usual measure of level, in decibels. A sample of 1 that does not move has 0.
double level(std::span<const float> sound)
{
    double sum = 0;
    for (const float sample : sound)
        sum += static_cast<double>(sample) * sample;
    return 10 * std::log10(sum / static_cast<double>(sound.size()));
}

/// Where the first sample is that is not 0, in seconds.
double startOf(const std::vector<float>& sound)
{
    const auto first = std::ranges::find_if(sound, [](float sample) { return sample != 0; });
    return static_cast<double>(first - sound.begin()) / sampleRate;
}

} // namespace

TEST_CASE("nothing comes without a sound, and the end of a reverb is silent to the last sample")
{
    ReverbEffect effect(sampleRate);
    CHECK(effect.isSilent());
    CHECK(loudest(reverbOf(effect, plain, silent(0.5))) == 0.0f);
    CHECK(loudest(reverbOf(effect, plain, tone(200, 0.5, 0.000009f))) == 0.0f); // Nobody can hear that.
    CHECK(effect.isSilent());

    Reverb reverb = plain;
    reverb.length = ReverbLength{300};
    CHECK(loudest(reverbOf(effect, reverb, noise(0.1))) > 0.1f);
    CHECK_FALSE(effect.isSilent());
    const Sound tail = reverbOf(effect, reverb, silent(1.5));
    CHECK(effect.isSilent());
    CHECK(loudest(between(tail.left, 1, 1.5)) == 0.0f);
    CHECK(loudest(between(tail.right, 1, 1.5)) == 0.0f);
}

TEST_CASE("Gap is the time before the reverb, and it is not silent in between")
{
    Reverb reverb = plain;
    const double start = startOf(reverbOf(reverb, noise(0.4)).left);
    CHECK(start > 0.005);
    CHECK(start < 0.02);
    reverb.gap = ReverbGap{250};
    CHECK(startOf(reverbOf(reverb, noise(0.4)).left) == doctest::Approx(start + 0.25).epsilon(0.0001));

    ReverbEffect effect(sampleRate);
    Sound click = silent(0.24);
    click.left[0] = 1;
    CHECK(loudest(reverbOf(effect, reverb, click)) == 0.0f);
    CHECK_FALSE(effect.isSilent());
    CHECK(loudest(reverbOf(effect, reverb, silent(0.1))) > 0.0f);
}

TEST_CASE("Length is the time in which it gets 60 dB quieter")
{
    for (const int milliseconds : {ReverbLength::lowest, 600, 1800, ReverbLength::highest}) {
        CAPTURE(milliseconds);
        Reverb reverb = plain;
        reverb.length = ReverbLength{milliseconds};
        const double seconds = milliseconds / 1000.0;
        ReverbEffect effect(sampleRate);
        reverbOf(effect, reverb, noise(std::min(1.0, seconds)));
        const std::vector<float> tail = reverbOf(effect, reverb, silent(seconds)).left;
        const double early = level(between(tail, 0.1 * seconds, 0.3 * seconds));
        const double late = level(between(tail, 0.6 * seconds, 0.8 * seconds));
        CHECK(early - late == doctest::Approx(30).epsilon(0.13)); // Half of the length lies between them.
    }
}

TEST_CASE("the longest reverb after a loud sound has ended before an export stops waiting for it")
{
    Reverb reverb = plain;
    reverb.length = ReverbLength{ReverbLength::highest};
    reverb.gap = ReverbGap{ReverbGap::highest};
    ReverbEffect effect(sampleRate);
    reverbOf(effect, reverb, noise(2));
    reverbOf(effect, reverb, silent(6));
    CHECK_FALSE(effect.isSilent());
    reverbOf(effect, reverb, silent(4));
    CHECK(effect.isSilent());
}

TEST_CASE("a steady sound comes back about as loud as it is, with every Length, and Volume makes it quieter")
{
    const Sound steady = noise(3);
    for (const int milliseconds : {ReverbLength::lowest, 600, 1800, ReverbLength::highest}) {
        CAPTURE(milliseconds);
        Reverb reverb = plain;
        reverb.length = ReverbLength{milliseconds};
        const Sound heard = reverbOf(reverb, steady);
        CHECK(level(between(heard.left, 2, 3)) - level(steady.left) == doctest::Approx(-3).epsilon(0.7));
        CHECK(level(between(heard.right, 2, 3)) - level(steady.right) == doctest::Approx(-3).epsilon(0.7));
    }

    Reverb half = plain;
    half.volume = Volume{50};
    const Sound whole = reverbOf(plain, noise(0.2));
    const Sound quieter = reverbOf(half, noise(0.2));
    CHECK(loudest(quieter) == doctest::Approx(loudest(whole) / 2).epsilon(0.0001));
    half.volume = Volume{0};
    CHECK(loudest(reverbOf(half, noise(0.2))) == 0.0f);
}

TEST_CASE("Low cut takes low tones away, High cut high ones, and neither changes much for the others")
{
    const auto levelOf = [](double hertz, int lowCut, int highCut) {
        Reverb reverb = plain;
        reverb.length = ReverbLength{600};
        reverb.lowCut = LowCut{lowCut};
        reverb.highCut = HighCut{highCut};
        return level(between(reverbOf(reverb, tone(hertz, 1.5)).left, 0.5, 1.5));
    };
    const double low = levelOf(60, 20, 20000);
    CHECK(levelOf(60, 200, 20000) < low - 9);
    CHECK(levelOf(60, 1000, 20000) < low - 22);
    CHECK(levelOf(60, 20, 2000) > low - 1);

    const double high = levelOf(8000, 20, 20000);
    CHECK(levelOf(8000, 20, 6000) < high - 4);
    CHECK(levelOf(8000, 20, 1000) < high - 18);
    CHECK(levelOf(8000, 200, 20000) > high - 1);
}

TEST_CASE("high tones end sooner than low ones")
{
    const auto lossIn = [](double hertz) {
        Reverb reverb = plain;
        reverb.length = ReverbLength{1000};
        reverb.highCut = HighCut{4000};
        ReverbEffect effect(sampleRate);
        reverbOf(effect, reverb, tone(hertz, 0.5));
        const std::vector<float> tail = reverbOf(effect, reverb, silent(0.6)).left;
        return level(between(tail, 0.05, 0.15)) - level(between(tail, 0.35, 0.45));
    };
    CHECK(lossIn(300) < 26);
    CHECK(lossIn(4000) > 28);
}

TEST_CASE("a sound on one side comes back on both, and the two sides are different")
{
    Sound sound = noise(1);
    std::ranges::fill(sound.right, 0.0f);
    const Sound heard = reverbOf(plain, sound);
    const double left = level(between(heard.left, 0.5, 1));
    const double right = level(between(heard.right, 0.5, 1));
    CHECK(left == doctest::Approx(right).epsilon(0.15));

    const Sound middle = reverbOf(plain, noise(1));
    double together = 0;
    double alone = 0;
    for (std::size_t frame = framesIn(0.2); frame < middle.left.size(); ++frame) {
        together += static_cast<double>(middle.left[frame]) * middle.right[frame];
        alone += static_cast<double>(middle.left[frame]) * middle.left[frame];
    }
    CHECK(std::abs(together / alone) < 0.1);
}

TEST_CASE("nothing that changes while it sounds makes a jump")
{
    const Sound held = tone(100, 0.5, 0.5f);
    const Reverb start{.length = ReverbLength{1500}, .volume = Volume{100}};
    struct Change {
        std::string name;
        std::vector<Reverb> settings;
    };
    const auto with = [&](auto change) {
        Reverb reverb = start;
        change(reverb);
        return reverb;
    };
    std::vector<Reverb> dragged;
    for (int turn = 0; turn < 60; ++turn)
        dragged.push_back(with([&](Reverb& reverb) {
            reverb.length = ReverbLength{200 + turn * 80};
            reverb.gap = ReverbGap{turn * 4};
        }));
    const std::vector<Change> all{
        {"longer", {with([](Reverb& reverb) { reverb.length = ReverbLength{5000}; })}},
        {"shorter", {with([](Reverb& reverb) { reverb.length = ReverbLength{200}; })}},
        {"gap", {with([](Reverb& reverb) { reverb.gap = ReverbGap{200}; })}},
        {"low cut", {with([](Reverb& reverb) { reverb.lowCut = LowCut{1000}; })}},
        {"high cut", {with([](Reverb& reverb) { reverb.highCut = HighCut{200}; })}},
        {"volume", {with([](Reverb& reverb) { reverb.volume = Volume{0}; })}},
        {"dragged", dragged},
        {"dragged back", {dragged.rbegin(), dragged.rend()}},
    };
    const float usual = steepest(reverbOf(start, tone(100, 1, 0.5f)).left);
    REQUIRE(usual > 0.002f);
    for (const Change& each : all) {
        CAPTURE(each.name);
        ReverbEffect effect(sampleRate);
        Sound heard = reverbOf(effect, start, held);
        for (const Reverb& reverb : each.settings)
            heard.append(reverbOf(effect, reverb, tone(100, 0.01, 0.5f)));
        heard.append(reverbOf(effect, each.settings.back(), held));
        CHECK(steepest(heard.left) < 2 * usual);
        CHECK(steepest(heard.right) < 2 * usual);
    }
}

TEST_CASE("a Length that goes up and down all the time under a loud sound never makes it grow")
{
    ReverbEffect effect(sampleRate);
    const Sound loud = noise(0.02);
    float most = 0;
    for (int turn = 0; turn < 500; ++turn) {
        Reverb reverb = plain;
        reverb.length = ReverbLength{turn % 2 == 0 ? ReverbLength::highest : 3000};
        most = std::max(most, loudest(reverbOf(effect, reverb, loud)));
    }
    CHECK(most > 0.5f);
    CHECK(most < 6);
}

TEST_CASE("a Gap that gets much shorter while nothing is heard yet ends that reverb, and the next sound has one")
{
    Reverb reverb = plain;
    reverb.length = ReverbLength{200};
    reverb.gap = ReverbGap{250};
    ReverbEffect effect(sampleRate);
    reverbOf(effect, reverb, noise(0.01));
    CHECK(loudest(reverbOf(effect, reverb, silent(0.1))) == 0.0f);
    reverb.gap = ReverbGap{0};
    CHECK(loudest(reverbOf(effect, reverb, silent(0.1))) < 0.00001f);
    CHECK(effect.isSilent());
    CHECK(loudest(reverbOf(effect, reverb, noise(0.05))) > 0.1f);
}

TEST_CASE("blocks of any size give the same samples, however sounds, pauses and settings follow each other")
{
    struct Piece {
        Reverb reverb;
        Sound sound;
    };
    std::mt19937 dice(7);
    const auto roll = [&](int from, int to) { return from + static_cast<int>(dice() % (to - from + 1)); };
    std::vector<Piece> pieces;
    for (int number = 0; number < 80; ++number) {
        const double seconds = roll(1, 60) / 1000.0;
        const bool isPause = roll(0, 2) > 0;
        pieces.push_back({{.length = ReverbLength{roll(200, number % 2 == 0 ? 300 : 900)},
                              .gap = ReverbGap{roll(0, 3) * 60},
                              .lowCut = LowCut{roll(20, 1000)},
                              .highCut = HighCut{roll(200, 9000)},
                              .volume = Volume{roll(0, 100)}},
            isPause ? silent(number % 10 == 0 ? 1.2 : seconds) : noise(seconds)});
    }
    const auto inBlocksOf = [&](int block) {
        ReverbEffect effect(sampleRate);
        Sound all(0);
        int ends = 0;
        for (const Piece& piece : pieces) {
            const bool wasSilent = effect.isSilent();
            all.append(reverbOf(effect, piece.reverb, piece.sound, block));
            ends += !wasSilent && effect.isSilent() ? 1 : 0;
        }
        CHECK(ends > 3);
        return std::pair(all.left, all.right);
    };
    const auto whole = inBlocksOf(1 << 20);
    CHECK(loudest(whole.first) > 0.1f);
    for (const int block : {1, 77, 512})
        CHECK(inBlocksOf(block) == whole);
}

TEST_CASE("after an end it is like a new one, so that Play and an export give the same")
{
    ReverbEffect used(sampleRate);
    reverbOf(used, plain, noise(0.3));
    used.clear();
    CHECK(used.isSilent());
    CHECK(loudest(reverbOf(used, plain, silent(0.3))) == 0.0f);
    const Sound again = reverbOf(used, plain, noise(0.3));
    const Sound first = reverbOf(plain, noise(0.3));
    CHECK(again.left == first.left);
    CHECK(again.right == first.right);
}

TEST_CASE("the longest settings fit at every sample rate")
{
    const Reverb longest{.length = ReverbLength{ReverbLength::highest}, .gap = ReverbGap{ReverbGap::highest}};
    for (const double rate : {8000.0, 44100.0, 96000.0, 192000.0}) {
        CAPTURE(rate);
        ReverbEffect effect(rate);
        const auto due = static_cast<std::size_t>(0.25 * rate);
        std::vector<float> in(2 * due);
        in[0] = 1;
        std::vector<float> left(in.size());
        std::vector<float> right(in.size());
        effect.follow(longest);
        effect.addTo({left, right}, {in, in});
        CHECK(loudest(std::span(left).first(due)) == 0.0f);
        CHECK(loudest(std::span(left).subspan(due)) > 0.001f);
        CHECK(loudest(std::span(left).subspan(due)) < 1);
    }
}

TEST_CASE("only the constructor takes memory")
{
    ReverbEffect effect(sampleRate);
    Sound in = noise(0.1);
    Sound out = silent(0.1);
    const std::size_t before = allocationsOnThisThread();
    for (const int milliseconds : {200, 5000, 1000}) {
        effect.follow({.length = ReverbLength{milliseconds}, .gap = ReverbGap{milliseconds / 20}});
        effect.addTo({out.left, out.right}, {in.left, in.right});
    }
    effect.clear();
    CHECK(allocationsOnThisThread() == before);
}
