// The split of a sound into its bass and the rest.

#include "synth/mix/BassSplit.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 48000;

BassSplit::Parts next(BassSplit& split, const Lanes& sounds, const BassSplit::Point& point, float share = 1)
{
    BassSplit::Parts parts;
    Lanes shares;
    shares.fill(share);
    split.letThrough({&sounds, 1}, {&shares, 1}, {&point, 1}, {&parts, 1});
    return parts;
}

struct Loudness {
    float both = 0;
    float bass = 0;
    float rest = 0;
};

/// Of a tone of 0 dB, in decibels, after the split has settled.
Loudness ofTone(double hertz, float splitAt)
{
    BassSplit split;
    const auto point = BassSplit::Point::at(std::log2(splitAt), sampleRate);
    Loudness most;
    const int settled = static_cast<int>(sampleRate / 5);
    const int rounds = static_cast<int>(sampleRate * std::max(0.05, 4 / hertz));
    for (int frame = 0; frame < settled + rounds; ++frame) {
        const auto sample = static_cast<float>(std::sin(2 * std::numbers::pi * hertz * frame / sampleRate));
        const BassSplit::Parts parts = next(split, {sample}, point);
        const float both = parts.both[0], bass = parts.bass[0];
        if (frame < settled)
            continue;
        most.both = std::max(most.both, std::abs(both));
        most.bass = std::max(most.bass, std::abs(bass));
        most.rest = std::max(most.rest, std::abs(both - bass));
    }
    for (float* each : {&most.both, &most.bass, &most.rest})
        *each = 20 * std::log10(*each);
    return most;
}

} // namespace

TEST_CASE("the bass and the rest each fall by 24 dB per octave, and together they are as loud as before")
{
    for (const float splitAt : {60.0f, 150.0f, 500.0f}) {
        CAPTURE(splitAt);
        const auto isAbout = [](float decibels) { return doctest::Approx(decibels).epsilon(0.02); };
        const Loudness there = ofTone(splitAt, splitAt);
        CHECK(there.bass == isAbout(-6));
        CHECK(there.rest == isAbout(-6));
        const Loudness above = ofTone(4 * splitAt, splitAt);
        CHECK(above.bass == isAbout(-48.2f));
        CHECK(above.rest > -0.1f);
        const Loudness below = ofTone(splitAt / 4, splitAt);
        CHECK(below.bass > -0.1f);
        CHECK(below.rest == isAbout(-48.2f));
        for (const float octaves : {-2.0f, -1.0f, -0.5f, 0.0f, 0.5f, 1.0f, 2.0f}) {
            CAPTURE(octaves);
            CHECK(std::abs(ofTone(splitAt * std::exp2(octaves), splitAt).both) < 0.05f);
        }
    }
}

TEST_CASE("the split holds nothing any more soon after a sound has ended, or after one that is no number")
{
    BassSplit split;
    const auto point = BassSplit::Point::at(std::log2(60.0f), sampleRate);
    constexpr std::size_t used = 3;
    const auto play = [&](float sample) {
        Lanes sounds{};
        sounds[used] = sample;
        return next(split, sounds, point).both[used];
    };
    for (int frame = 0; frame < 4800; ++frame)
        play(1);
    CHECK_FALSE(split.isSilent());
    for (int frame = 0; frame < 4800; ++frame)
        play(0);
    CHECK(split.isSilent());

    play(std::nanf(""));
    CHECK(play(0) == 0);
}

TEST_CASE("a lane of which nothing is heard leaves nothing behind in the split")
{
    BassSplit split;
    const auto point = BassSplit::Point::at(std::log2(60.0f), sampleRate);
    next(split, {1}, point);
    CHECK_FALSE(split.isSilent());
    next(split, {1}, point, 0);
    CHECK(split.isSilent());
}
