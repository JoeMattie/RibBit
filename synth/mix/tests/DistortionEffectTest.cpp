#include "synth/mix/DistortionEffect.h"

#include "synth/mix/EffectChain.h"
#include "synth/mix/EffectRack.h"
#include "synth/mix/Headroom.h"
#include "synth/mix/tests/ThroughTracks.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <numbers>
#include <span>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::throughtracks;

namespace {

struct Settings {
    HeardValue gain{60};
    HeardValue bass{50};
    HeardValue treble{50};
    HeardValue scoop{0};
    HeardValue sweetSpot{525};
    HeardValue volume{0};

    operator HeardDistortion() const
    {
        return {.gain = gain, .bass = bass, .treble = treble, .scoop = scoop, .sweetSpot = sweetSpot, .volume = volume};
    }
};

void run(DistortionEffect& effect, Tracks& tracks, const Settings& settings, const Amounts& amounts)
{
    run(effect, tracks, [&](int) { effect.follow(settings, amounts); });
}

Sound afterwards(const Sound& sound, const Settings& settings, float amount = all, double rate = usualRate)
{
    const std::function<void(DistortionEffect&, int)> follow = [&](DistortionEffect& effect, int) {
        effect.follow(settings, allTracks(amount));
    };
    return soundThrough(sound, follow, rate);
}

double rmsOf(std::span<const float> sound)
{
    double sum = 0;
    for (const float s : sound)
        sum += static_cast<double>(s) * s;
    return std::sqrt(sum / static_cast<double>(std::max<std::size_t>(1, sound.size())));
}

/// Share of signal energy at the 3rd harmonic and above (for a pure sine at `fundamentalHz`).
double harmonicShare(std::span<const float> sound, double fundamentalHz, double rate)
{
    const std::size_t n = sound.size();
    double re = 0, im = 0, total = 0;
    for (std::size_t i = 0; i < n; ++i) {
        const double x = sound[i];
        const double phase = 2.0 * std::numbers::pi * fundamentalHz * static_cast<double>(i) / rate;
        re += x * std::cos(phase);
        im += x * std::sin(phase);
        total += x * x;
    }
    const double fundEnergy = 2.0 * (re * re + im * im) / static_cast<double>(n);
    return total > 1e-12 ? std::max(0.0, (total - fundEnergy) / total) : 0.0;
}

} // namespace

TEST_CASE("distortion hears its sliders as the song has them, and volume in whole decibels")
{
    const Distortion d{.gain{75}, .bass{60}, .treble{40}, .scoop{-35}, .sweetSpot{1200}, .volume{-7}, .isOn = false};
    const HeardDistortion heard{
        .gain = {75}, .bass = {60}, .treble = {40}, .scoop = {-35}, .sweetSpot = {1200}, .volume = {-3.5f},
        .isOn = false};
    CHECK(asHeard(d) == heard);
    CHECK(asHeard(Distortion{}) == HeardDistortion(Settings{}));
}

TEST_CASE("a track that does not go through distortion keeps its exact samples, and does not allocate")
{
    const Sound sound = tone(Wave::saw, 2, 480, -6, 20);
    DistortionEffect effect(usualRate);
    Tracks tracks(static_cast<int>(sound.size()));
    tracks.fillWithNoise(0.2f);
    tracks.put(2, sound);
    tracks.put(7, sound);
    Amounts amounts = allTracks(all);
    amounts[7] = {0};

    const Settings settings{.gain = {80}, .scoop = {40}};
    const std::function<void(int)> follow = [&](int) { effect.follow(settings, amounts); };
    const std::size_t before = allocationsOnThisThread();
    run(effect, tracks, follow);
    CHECK(allocationsOnThisThread() == before);
    CHECK(std::ranges::equal(tracks.left(7), sound));
    CHECK_FALSE(std::ranges::equal(tracks.left(2), sound));
}

TEST_CASE("gain 0% stays clean while high gain adds strong hard-edge harmonics")
{
    const Sound sine = tone(Wave::sine, 4, 436, -6, 60);
    const Sound clean = afterwards(sine, Settings{.gain = {0}});
    const Sound driven = afterwards(sine, Settings{.gain = {85}});

    const std::span<const float> cleanSteady = std::span(clean).last(clean.size() / 2);
    const std::span<const float> drivenSteady = std::span(driven).last(driven.size() / 2);
    const double exactHz = 4.0 * usualRate / 436.0;
    CHECK(harmonicShare(cleanSteady, exactHz, usualRate) < 0.005);
    CHECK(harmonicShare(drivenSteady, exactHz, usualRate) > 0.20);
}

TEST_CASE("scoop cuts at sweet spot above 0 and lifts below 0, while bass and treble shape lows and highs")
{
    const Sound low = tone(Wave::sine, 1, 533, -12, 40);    // ~90 Hz
    const Sound mid = tone(Wave::sine, 8, 480, -12, 50);    // 800 Hz
    const Sound high = tone(Wave::sine, 40, 480, -12, 50);  // 4000 Hz

    const auto steadyRms = [](const Sound& s) { return rmsOf(std::span(s).last(s.size() / 2)); };

    const double flatMid = steadyRms(afterwards(mid, Settings{.gain = {0}, .scoop = {0}, .sweetSpot = {800}}));
    const double scoopedMid = steadyRms(afterwards(mid, Settings{.gain = {0}, .scoop = {100}, .sweetSpot = {800}}));
    const double liftedMid = steadyRms(afterwards(mid, Settings{.gain = {0}, .scoop = {-100}, .sweetSpot = {800}}));
    CHECK(scoopedMid < 0.25 * flatMid);
    CHECK(liftedMid > 2.2 * flatMid);

    const double lowCut = steadyRms(afterwards(low, Settings{.gain = {0}, .bass = {0}}));
    const double lowBoost = steadyRms(afterwards(low, Settings{.gain = {0}, .bass = {100}}));
    CHECK(lowBoost > 4.0 * lowCut);

    const double highCut = steadyRms(afterwards(high, Settings{.gain = {0}, .treble = {0}}));
    const double highBoost = steadyRms(afterwards(high, Settings{.gain = {0}, .treble = {100}}));
    CHECK(highBoost > 4.0 * highCut);
}

TEST_CASE("distortion stays bounded and decays to silence across 44.1 to 192 kHz")
{
    for (const double rate : {44100.0, 48000.0, 96000.0, 192000.0}) {
        CAPTURE(rate);
        DistortionEffect effect(rate);
        const int driveFrames = static_cast<int>(0.2 * rate);
        const int restFrames = static_cast<int>(0.5 * rate);
        Tracks tracks(driveFrames + restFrames);
        for (int f = 0; f < driveFrames; ++f) {
            const float x = f == 0 ? 8.0f * fullLevel
                                   : 1.5f * fullLevel * static_cast<float>(std::sin(2.0 * std::numbers::pi * 220.0 * f / rate));
            tracks.left(0)[static_cast<std::size_t>(f)] = x;
            tracks.right(0)[static_cast<std::size_t>(f)] = x;
        }
        const Settings extreme{.gain = {100}, .bass = {100}, .treble = {100}, .scoop = {-100}, .sweetSpot = {150},
            .volume = {12}};
        run(effect, tracks, extreme, allTracks(all));
        float peak = 0;
        for (const float s : tracks.left(0)) {
            REQUIRE(std::isfinite(s));
            peak = std::max(peak, std::abs(s));
        }
        CHECK(peak <= 2.01f * fullLevel);
        CHECK(effect.isSilent());
    }
}

TEST_CASE("distortion in WhenNeeded stays null until makeRoomFor allocates it")
{
    EffectRack::Passage passage(usualRate);
    CHECK(passage.distortion.get() == nullptr);
    CHECK(passage.isSilent());
    passage.makeDistortion(usualRate);
    CHECK(passage.distortion.get() != nullptr);
    CHECK(passage.isSilent());
}

TEST_CASE("waking from rest after silence starts on the settled bias without a pop at driven Gain")
{
    for (const float gain : {60.0f, 100.0f}) {
        CAPTURE(gain);
        const int silence = static_cast<int>(0.35 * usualRate);
        const int noteFrames = static_cast<int>(0.15 * usualRate);
        Sound input(static_cast<std::size_t>(silence + noteFrames), 0.0f);
        const double amplitude = 0.01 * fullLevel; // Quiet note, about -40 dB.
        for (int frame = 0; frame < noteFrames; ++frame) {
            const double phase = 2.0 * std::numbers::pi * 220.0 * frame / usualRate;
            input[static_cast<std::size_t>(silence + frame)] = static_cast<float>(amplitude * std::sin(phase));
        }

        const Sound output = afterwards(input, Settings{.gain = {gain}});
        const auto steepest = [&](std::size_t from, std::size_t to) {
            float most = 0;
            for (std::size_t frame = std::max<std::size_t>(from, 1); frame < to; ++frame)
                most = std::max(most, std::abs(output[frame] - output[frame - 1]));
            return most;
        };
        const float wake = steepest(static_cast<std::size_t>(silence), static_cast<std::size_t>(silence) + 256);
        const float steady = steepest(output.size() - 2048, output.size());
        CHECK(steady > 0);
        CHECK(wake < 4.0f * steady);
    }
}

TEST_CASE("gain 0% passes a full-level sine at unity and Volume boosts scale linearly")
{
    // Peak of one fullLevel, the 0 dB level the tone helper and the effect use.
    const Sound sine = tone(Wave::sine, 4, 480, -3.0103, 60);
    const std::span<const float> steady = std::span(sine).last(sine.size() / 2);
    const double inputRms = rmsOf(steady);
    const float inputPeak = loudest(steady);

    const Sound clean = afterwards(sine, Settings{.gain = {0}});
    const std::span<const float> cleanSteady = std::span(clean).last(clean.size() / 2);
    CHECK(std::abs(inDecibels(rmsOf(cleanSteady) / inputRms) - 0.0) < 0.05);
    CHECK(std::abs(inDecibels(static_cast<double>(loudest(cleanSteady)) / inputPeak) - 0.0) < 0.05);
    CHECK(harmonicShare(cleanSteady, 4.0 * usualRate / 480.0, usualRate) < 1e-4);

    const Sound quiet = tone(Wave::sine, 4, 480, -18.0, 60);
    const double quietRms = rmsOf(std::span(quiet).last(quiet.size() / 2));
    for (const float db : {6.0f, 12.0f, 18.0f}) {
        CAPTURE(db);
        const Sound boosted = afterwards(quiet, Settings{.gain = {0}, .volume = {db}});
        const std::span<const float> boostedSteady = std::span(boosted).last(boosted.size() / 2);
        CHECK(std::abs(inDecibels(rmsOf(boostedSteady) / quietRms) - db) < 0.05);
        CHECK(harmonicShare(boostedSteady, 4.0 * usualRate / 480.0, usualRate) < 1e-4);
    }
}
