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
    HeardValue magic{0};
    Distortion::Ball ball = Distortion::Ball::roll;
    bool sync = true;
    DistortionSteps steps{4};
    HeardValue speed{1};

    operator HeardDistortion() const
    {
        return {.gain = gain,
            .bass = bass,
            .treble = treble,
            .scoop = scoop,
            .sweetSpot = sweetSpot,
            .volume = volume,
            .magic = magic,
            .ball = ball,
            .sync = sync,
            .steps = steps,
            .speed = speed};
    }
};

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

double rmsDiff(std::span<const float> a, std::span<const float> b)
{
    REQUIRE(a.size() == b.size());
    double sum = 0;
    for (std::size_t i = 0; i < a.size(); ++i) {
        const double d = static_cast<double>(a[i]) - static_cast<double>(b[i]);
        sum += d * d;
    }
    return std::sqrt(sum / static_cast<double>(std::max<std::size_t>(1, a.size())));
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

Sound runWithTrigger(const Sound& sound,
    const Settings& settings,
    std::uint8_t velocity,
    int framesLate,
    int blockSize,
    std::uint32_t* hitsOut = nullptr)
{
    DistortionEffect effect(usualRate);
    Tracks tracks(static_cast<int>(sound.size()));
    tracks.put(0, sound);
    const Amounts amounts = allTracks(all);
    const int total = static_cast<int>(sound.size());
    for (int pos = 0; pos < total; pos += blockSize) {
        const int count = std::min(blockSize, total - pos);
        effect.follow(settings, amounts, usualRate / 8.0);
        Sidechains sc;
        sc.framesLate = framesLate;
        if (pos == 0 && velocity > 0)
            sc.notes.velocity[0] = velocity;
        effect.letThrough(tracks.part(pos, count), std::nullopt, sc);
    }
    if (hitsOut != nullptr)
        *hitsOut = effect.bumperHits(0);
    return Sound(tracks.left(0).begin(), tracks.left(0).end());
}

} // namespace

TEST_CASE("distortion hears its sliders as the song has them, and volume and speed in their units")
{
    const Distortion d{.gain{75},
        .bass{60},
        .treble{40},
        .scoop{-35},
        .sweetSpot{1200},
        .volume{-7},
        .magic{80},
        .ball = Distortion::Ball::shoot,
        .sync = false,
        .steps{4},
        .speed{25},
        .isOn = false};
    const HeardDistortion heard{.gain = {75},
        .bass = {60},
        .treble = {40},
        .scoop = {-35},
        .sweetSpot = {1200},
        .volume = {-3.5f},
        .magic = {80},
        .ball = Distortion::Ball::shoot,
        .sync = false,
        .steps{4},
        .speed = {2.5f},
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

    const Settings settings{.gain = {80}, .scoop = {40}, .magic = {80}, .ball = Distortion::Ball::shoot, .sync = false,
        .speed = {2.0f}};
    const std::size_t before = allocationsOnThisThread();
    const int total = static_cast<int>(sound.size());
    for (int pos = 0; pos < total; pos += 128) {
        const int count = std::min(128, total - pos);
        effect.follow(settings, amounts);
        Sidechains sc;
        if (pos == 0)
            sc.notes.velocity[2] = 120;
        effect.letThrough(tracks.part(pos, count), std::nullopt, sc);
    }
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

TEST_CASE("gain 0% with magic acts as a clean phaser without hard distortion")
{
    const Sound saw = tone(Wave::saw, 2, 480, -8, 100);
    const Sound dry = afterwards(saw, Settings{.gain = {0}, .magic = {0}});
    const Sound cleanPhaser =
        afterwards(saw, Settings{.gain = {0}, .magic = {80}, .ball = Distortion::Ball::roll, .sync = false, .speed = {2.0f}});
    const Sound dirtyPhaser =
        afterwards(saw, Settings{.gain = {75}, .magic = {80}, .ball = Distortion::Ball::roll, .sync = false, .speed = {2.0f}});

    CHECK(rmsDiff(dry, cleanPhaser) > 0.03);
    CHECK(rmsDiff(cleanPhaser, dirtyPhaser) > 0.05);

    const Sound sine = tone(Wave::sine, 4, 436, -12, 80);
    const Sound phasedSine = afterwards(
        sine, Settings{.gain = {0}, .magic = {80}, .ball = Distortion::Ball::shoot, .sync = false, .speed = {1.0f}});
    const double exactHz = 4.0 * usualRate / 436.0;
    CHECK(harmonicShare(std::span(phasedSine).last(phasedSine.size() / 2), exactHz, usualRate) < 0.01);
}

TEST_CASE("shoot bounces deterministically on note triggers, responds to velocity, and differs clearly from roll")
{
    const Sound saw = tone(Wave::saw, 2, 480, -8, 100); // 1 second at 48 kHz
    const Settings rollSettings{.gain = {72},
        .scoop = {35},
        .magic = {80},
        .ball = Distortion::Ball::roll,
        .sync = false,
        .speed = {1.0f}};
    Settings shootSettings = rollSettings;
    shootSettings.ball = Distortion::Ball::shoot;

    std::uint32_t loudHits = 0;
    std::uint32_t softHits = 0;
    const Sound rolled = runWithTrigger(saw, rollSettings, 127, 0, 256);
    const Sound shotLoud = runWithTrigger(saw, shootSettings, 127, 0, 256, &loudHits);
    const Sound shotSoft = runWithTrigger(saw, shootSettings, 32, 0, 256, &softHits);
    const Sound shotQuiet = runWithTrigger(saw, shootSettings, 0, 0, 256);

    CHECK(loudHits >= 10);
    CHECK(softHits > 0);
    CHECK(rmsDiff(rolled, shotLoud) > 0.04);
    CHECK(rmsDiff(shotLoud, shotSoft) > 0.02);
    CHECK(rmsDiff(shotLoud, shotQuiet) > 0.04);
}

TEST_CASE("shoot with Sidechains::framesLate is bit-identical across variable block sizes")
{
    const Sound saw = tone(Wave::saw, 2, 480, -8, 60);
    const Settings shootSettings{.gain = {75},
        .magic = {85},
        .ball = Distortion::Ball::shoot,
        .sync = false,
        .speed = {1.5f}};
    const Sound by512 = runWithTrigger(saw, shootSettings, 115, 144, 512);
    const Sound by73 = runWithTrigger(saw, shootSettings, 115, 144, 73);
    const Sound by17 = runWithTrigger(saw, shootSettings, 115, 144, 17);
    const Sound immediate = runWithTrigger(saw, shootSettings, 115, 0, 512);

    CHECK(by73 == by512);
    CHECK(by17 == by512);
    CHECK(by512 != immediate);
}

TEST_CASE("scoop cuts at sweet spot above 0 and lifts below 0, while bass and treble shape lows and highs")
{
    const Sound low = tone(Wave::sine, 1, 533, -12, 40);
    const Sound mid = tone(Wave::sine, 8, 480, -12, 50);
    const Sound high = tone(Wave::sine, 40, 480, -12, 50);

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

TEST_CASE("phaser-around-distortion feedback loop stays unconditionally bounded and decays across 44.1 to 192 kHz")
{
    for (const double rate : {44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0}) {
        for (const float sweet : {150.0f, 4000.0f}) {
            for (const float scoop : {-100.0f, 100.0f}) {
                CAPTURE(rate);
                CAPTURE(sweet);
                CAPTURE(scoop);
                DistortionEffect effect(rate);
                const int driveFrames = static_cast<int>(0.15 * rate);
                const int restFrames = static_cast<int>(1.1 * rate);
                Tracks tracks(driveFrames + restFrames);
                for (int f = 0; f < driveFrames; ++f) {
                    const float x = f == 0
                        ? 8.0f * fullLevel
                        : 1.5f * fullLevel * static_cast<float>(std::sin(2.0 * std::numbers::pi * 220.0 * f / rate));
                    tracks.left(0)[static_cast<std::size_t>(f)] = x;
                    tracks.right(0)[static_cast<std::size_t>(f)] = x;
                }
                const Settings extreme{.gain = {100},
                    .bass = {100},
                    .treble = {100},
                    .scoop = {scoop},
                    .sweetSpot = {sweet},
                    .volume = {12},
                    .magic = {100},
                    .ball = Distortion::Ball::shoot,
                    .sync = false,
                    .speed = {4.0f}};
                const int total = driveFrames + restFrames;
                for (int pos = 0; pos < total; pos += 256) {
                    const int count = std::min(256, total - pos);
                    effect.follow(extreme, allTracks(all));
                    Sidechains sc;
                    if (pos == 0)
                        sc.notes.velocity[0] = 127;
                    effect.letThrough(tracks.part(pos, count), std::nullopt, sc);
                }
                float peak = 0;
                for (const float s : tracks.left(0)) {
                    REQUIRE(std::isfinite(s));
                    peak = std::max(peak, std::abs(s));
                }
                const std::span<const float> tail = tracks.left(0).last(static_cast<std::size_t>(0.1 * rate));
                CHECK(peak <= 2.01f * fullLevel);
                CHECK(rmsOf(tail) < 1e-6);
                CHECK(effect.isSilent());
                CHECK(effect.isAtRest());
            }
        }
    }
}

TEST_CASE("distortion in WhenNeeded stays null until makeRoomFor allocates it")
{
    EffectRack::Passage passage(usualRate);
    CHECK(passage.distortion.get() == nullptr);
    CHECK(passage.isSilent());
    CHECK(passage.isAtRest());
    passage.makeDistortion(usualRate);
    CHECK(passage.distortion.get() != nullptr);
    CHECK(passage.isSilent());
    CHECK(passage.isAtRest());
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

TEST_CASE("switching Ball from Shoot to Roll mid-bounce rests and does not replay stale shots")
{
    Settings shoot{.gain = {60}, .magic = {80}, .ball = Distortion::Ball::shoot, .sync = false, .speed = {2.0f}};
    Settings roll = shoot;
    roll.ball = Distortion::Ball::roll;

    const int total = static_cast<int>(1.3 * usualRate);
    Tracks tracks(total);
    const int audioFrames = static_cast<int>(0.1 * usualRate);
    for (int f = 0; f < audioFrames; ++f) {
        const float x = 0.1f * fullLevel * static_cast<float>(std::sin(2.0 * std::numbers::pi * 220.0 * f / usualRate));
        tracks.left(0)[static_cast<std::size_t>(f)] = x;
        tracks.right(0)[static_cast<std::size_t>(f)] = x;
    }
    DistortionEffect effect(usualRate);
    const Amounts amounts = allTracks(all);
    int pos = 0;
    const auto advance = [&](int until, bool trigger, const Settings& settings) {
        while (pos < until) {
            const int count = std::min(64, until - pos);
            effect.follow(settings, amounts);
            Sidechains sc;
            if (trigger && pos == 0)
                sc.notes.velocity[0] = 127;
            effect.letThrough(tracks.part(pos, count), std::nullopt, sc);
            pos += count;
        }
    };
    advance(static_cast<int>(0.06 * usualRate), true, shoot);
    CHECK(effect.bumperHits(0) > 0);
    // Queue a delayed shot just before going to Roll, so clearing queued shots is covered too.
    {
        const int count = 64;
        effect.follow(shoot, amounts);
        Sidechains sc;
        sc.framesLate = static_cast<int>(0.1 * usualRate);
        sc.notes.velocity[0] = 127;
        effect.letThrough(tracks.part(pos, count), std::nullopt, sc);
        pos += count;
    }
    advance(total, false, roll);
    CHECK(effect.isAtRest());

    const std::uint32_t hitsAtRest = effect.bumperHits(0);
    Tracks fresh(static_cast<int>(0.3 * usualRate));
    for (int at = 0; at < fresh.frames; at += 64) {
        effect.follow(shoot, amounts);
        effect.letThrough(fresh.part(at, std::min(64, fresh.frames - at)));
    }
    CHECK(effect.bumperHits(0) == hitsAtRest);
    CHECK(effect.isAtRest());
}

TEST_CASE("phaser feedback tail decays smoothly without a hard chop at the rest boundary")
{
    const int driveFrames = static_cast<int>(0.15 * usualRate);
    const int restFrames = static_cast<int>(1.1 * usualRate);
    for (const float gain : {0.0f, 100.0f}) {
        CAPTURE(gain);
        Sound input(static_cast<std::size_t>(driveFrames + restFrames), 0.0f);
        for (int f = 0; f < driveFrames; ++f) {
            const float x = f == 0 ? 8.0f * fullLevel
                : 1.5f * fullLevel * static_cast<float>(std::sin(2.0 * std::numbers::pi * 220.0 * f / usualRate));
            input[static_cast<std::size_t>(f)] = x;
        }
        const Settings settings{.gain = {gain}, .sweetSpot = {150}, .magic = {100}};
        const Sound output = afterwards(input, settings);
        const auto peakAt = [&](int startFrame, int frames) {
            const int end = std::min(startFrame + frames, static_cast<int>(output.size()));
            float most = 0;
            for (int f = startFrame; f < end; ++f)
                most = std::max(most, std::abs(output[static_cast<std::size_t>(f)]) / fullLevel);
            return most;
        };
        const auto stepAt = [&](int startFrame, int frames) {
            const int end = std::min(startFrame + frames, static_cast<int>(output.size()));
            float most = 0;
            for (int f = std::max(startFrame, 1); f < end; ++f)
                most = std::max(most,
                    std::abs(output[static_cast<std::size_t>(f)] - output[static_cast<std::size_t>(f - 1)])
                        / fullLevel);
            return most;
        };
        // Full 0..1.1 s envelope: no window after the drive ends rises again, and no hard chop or self-oscillation.
        float previous = peakAt(driveFrames, static_cast<int>(0.05 * usualRate));
        for (int ms = 50; ms <= 1100; ms += 50) {
            CAPTURE(ms);
            const int start = driveFrames + static_cast<int>(ms * usualRate / 1000);
            const float peak = peakAt(start, static_cast<int>(0.05 * usualRate));
            CHECK(peak <= previous * 1.05f + 1e-6f);
            previous = peak;
        }
        CHECK(stepAt(driveFrames + static_cast<int>(0.15 * usualRate), static_cast<int>(0.6 * usualRate)) < 2e-3f);
        // By 200 ms after the drive, the tail is well decayed and not self-oscillating, before any rest boundary.
        CHECK(peakAt(driveFrames + static_cast<int>(0.20 * usualRate), static_cast<int>(0.05 * usualRate)) < 0.05f);
        CHECK(peakAt(static_cast<int>(output.size()) - static_cast<int>(0.05 * usualRate), static_cast<int>(0.05 * usualRate)) < 1e-4f);
    }
}

TEST_CASE("LaneRests waits for output tail energy before it lets a lane rest")
{
    constexpr int framesOfRest = 100;
    constexpr int total = 420;
    std::array<Lanes, total> sounds{};
    std::array<Lanes, total> shares{};
    std::array<Lanes, total> tails{};
    for (int frame = 0; frame < total; ++frame) {
        shares[frame][0] = 1.0f;
        if (frame < 5)
            sounds[frame][0] = 1.0f;
        if (frame < 300)
            tails[frame][0] = 0.01f;
    }
    LaneRests rests;
    int events = 0;
    for (int frame = 0; frame < total; ++frame) {
        Lanes heard{};
        const Lanes awake = rests.beginFrame(sounds[frame], shares[frame], heard, framesOfRest, 1,
            [&](std::size_t) { ++events; });
        CHECK(awake[0] == (frame <= 300 ? 1.0f : 0.0f));
        rests.endFrame(awake, tails[frame], framesOfRest, 1, [&](std::size_t) { ++events; });
    }
    CHECK(events == 2); // Once when the sound wakes it, once when both the input and the tail have gone quiet.
    CHECK(rests.isAllAtRest(framesOfRest, 1));
}

TEST_CASE("turning any distortion stage back to neutral still rests after audio stops")
{
    struct Case {
        const char* name;
        Settings active;
        Settings neutral;
    };
    const Settings flat;
    const std::vector<Case> cases{
        {"magic", Settings{.gain = {60}, .magic = {80}}, Settings{.gain = {60}, .magic = {0}}},
        {"gain", Settings{.gain = {80}}, flat},
        {"bass", Settings{.gain = {0}, .bass = {100}}, Settings{.gain = {0}}},
        {"treble", Settings{.gain = {0}, .treble = {100}}, Settings{.gain = {0}}},
        {"scoop", Settings{.gain = {0}, .scoop = {100}}, Settings{.gain = {0}}},
    };

    for (const Case& each : cases) {
        CAPTURE(each.name);
        const int audioFrames = static_cast<int>(0.3 * usualRate);
        const int total = static_cast<int>(1.4 * usualRate);
        Tracks tracks(total);
        for (int f = 0; f < audioFrames; ++f) {
            const float x = fullLevel * static_cast<float>(std::sin(2.0 * std::numbers::pi * 220.0 * f / usualRate));
            tracks.left(0)[static_cast<std::size_t>(f)] = x;
            tracks.right(0)[static_cast<std::size_t>(f)] = x;
        }
        DistortionEffect effect(usualRate);
        const Amounts amounts = allTracks(all);
        const int changeAt = static_cast<int>(0.12 * usualRate);
        for (int pos = 0; pos < total; pos += 64) {
            const int count = std::min(64, total - pos);
            effect.follow(pos < changeAt ? each.active : each.neutral, amounts);
            effect.letThrough(tracks.part(pos, count));
        }
        CHECK(effect.isSilent());
        CHECK(effect.isAtRest());
    }
}

TEST_CASE("phaser feedback tail past 250 ms decays smoothly and stays block-size invariant")
{
    const int driveFrames = static_cast<int>(0.15 * usualRate);
    const int total = static_cast<int>(1.25 * usualRate);
    Sound input(static_cast<std::size_t>(total), 0.0f);
    for (int f = 0; f < driveFrames; ++f)
        input[static_cast<std::size_t>(f)]
            = 1.5f * fullLevel * static_cast<float>(std::sin(2.0 * std::numbers::pi * 150.0 * f / usualRate));
    const Settings settings{.gain = {0}, .sweetSpot = {150}, .volume = {24}, .magic = {100}};
    const auto render = [&](int blockSize) {
        DistortionEffect effect(usualRate);
        Tracks tracks(total);
        tracks.put(0, input);
        const Amounts amounts = allTracks(all);
        for (int pos = 0; pos < total; pos += blockSize) {
            const int count = std::min(blockSize, total - pos);
            effect.follow(settings, amounts);
            effect.letThrough(tracks.part(pos, count));
        }
        CHECK(effect.isSilent());
        CHECK(effect.isAtRest());
        return Sound(tracks.left(0).begin(), tracks.left(0).end());
    };
    const Sound by512 = render(512);
    const Sound by73 = render(73);
    const Sound by17 = render(17);
    CHECK(by73 == by512);
    CHECK(by17 == by512);

    const auto peakAt = [&](int startFrame, int frames) {
        const int end = std::min(startFrame + frames, static_cast<int>(by512.size()));
        float most = 0;
        for (int f = startFrame; f < end; ++f)
            most = std::max(most, std::abs(by512[static_cast<std::size_t>(f)]) / fullLevel);
        return most;
    };
    const auto stepAt = [&](int startFrame, int frames) {
        const int end = std::min(startFrame + frames, static_cast<int>(by512.size()));
        float most = 0;
        for (int f = std::max(startFrame, 1); f < end; ++f)
            most = std::max(most,
                std::abs(by512[static_cast<std::size_t>(f)] - by512[static_cast<std::size_t>(f - 1)]) / fullLevel);
        return most;
    };
    // The active tail rings past the 250 ms boundary; it must decay smoothly without a hard chop or oscillator.
    CHECK(peakAt(driveFrames + static_cast<int>(0.25 * usualRate), static_cast<int>(0.05 * usualRate)) > 1e-4f);
    float previous = peakAt(driveFrames, static_cast<int>(0.05 * usualRate));
    for (int ms = 50; ms <= 1100; ms += 50) {
        CAPTURE(ms);
        const int start = driveFrames + static_cast<int>(ms * usualRate / 1000);
        const float peak = peakAt(start, static_cast<int>(0.05 * usualRate));
        CHECK(peak <= previous * 1.05f + 1e-6f);
        previous = peak;
    }
    CHECK(stepAt(driveFrames + static_cast<int>(0.15 * usualRate), static_cast<int>(0.8 * usualRate)) < 2e-3f);
    CHECK(peakAt(static_cast<int>(by512.size()) - static_cast<int>(0.05 * usualRate),
              static_cast<int>(0.05 * usualRate)) < 1e-4f);
}


TEST_CASE("Shoot keeps both first collisions when a second note arrives on the rail")
{
    const auto play = [](bool first, bool second, bool transient) {
        DistortionEffect effect(usualRate);
        Tracks tracks(6000);
        Sound input(6000, 0.12f);
        if (transient)
            input[960] = 0.95f;
        tracks.put(0, input);
        effect.follow(Settings{.magic = {90}, .ball = Distortion::Ball::shoot, .sync = false}, allTracks(all));
        Sidechains sc;
        sc.notes.velocity[0] = first ? 110 : 0;
        effect.letThrough(tracks.part(0, 960), {}, sc);
        sc.notes.velocity[0] = second ? 90 : 0;
        effect.letThrough(tracks.part(960, 5040), {}, sc);
        return effect.bumperHits();
    };
    CHECK(play(true, true, false) == 2);
    CHECK(play(false, false, true) == 1);
    CHECK(play(false, true, true) == 1);
    CHECK(play(false, false, false) == 0);
}

TEST_CASE("Shoot keeps hitting bumpers under sustained equal-velocity sixteenths")
{
    DistortionEffect effect(48000);
    effect.follow(Settings{.magic = {90}, .ball = Distortion::Ball::shoot, .sync = false, .speed = {0.1f}},
        allTracks(all));
    Sidechains notes;
    notes.notes.onBus = true;
    std::fill_n(notes.notes.velocity.begin(), 8, 100);
    Tracks tracks(6000);
    for (int second = 0; second < 3; ++second) {
        const auto before = effect.bumperHits();
        for (int step = 0; step < 8; ++step)
            effect.letThrough(tracks.part(0, 6000), {}, notes);
        CHECK(effect.bumperHits() > before);
    }
}
