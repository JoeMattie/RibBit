#include "synth/mix/FlangerEffect.h"

#include "synth/mix/EffectChain.h"
#include "synth/mix/EffectRack.h"
#include "synth/mix/Headroom.h"
#include "synth/mix/Mixer.h"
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
    bool sync = false;
    FlangerSteps steps{16};
    HeardValue speed{0.35f};
    HeardValue depth{60};
    HeardValue delay{1.5f};
    HeardValue feedback{50};
    HeardValue stereo{50};
    HeardValue mix{50};
    bool throughZero = false;
    bool isOn = true;

    operator HeardFlanger() const
    {
        return {.sync = sync,
            .steps = steps,
            .speed = speed,
            .depth = depth,
            .delay = delay,
            .feedback = feedback,
            .stereo = stereo,
            .mix = mix,
            .throughZero = throughZero,
            .isOn = isOn};
    }
};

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

std::pair<Sound, Sound> runStereo(const Sound& input, const Settings& settings, int blockSize = 256,
    double rate = usualRate)
{
    FlangerEffect effect(rate);
    Tracks tracks(static_cast<int>(input.size()));
    tracks.put(0, input);
    const Amounts amounts = allTracks(all);
    const int total = static_cast<int>(input.size());
    for (int pos = 0; pos < total; pos += blockSize) {
        const int count = std::min(blockSize, total - pos);
        effect.follow(settings, amounts, rate / 8.0);
        effect.letThrough(tracks.part(pos, count));
    }
    return {Sound(tracks.left(0).begin(), tracks.left(0).end()),
        Sound(tracks.right(0).begin(), tracks.right(0).end())};
}

} // namespace

TEST_CASE("flanger hears its sliders in natural units")
{
    const Flanger f{.sync = true,
        .steps = FlangerSteps{32},
        .speed = FlangerSpeed{275},
        .depth = FlangerDepth{80},
        .delay = FlangerDelay{45},
        .feedback = FlangerFeedback{-75},
        .stereo = FlangerStereo{90},
        .mix = FlangerMix{40},
        .throughZero = true,
        .isOn = false};
    const HeardFlanger expected{.sync = true,
        .steps = FlangerSteps{32},
        .speed = {2.75f},
        .depth = {80},
        .delay = {4.5f},
        .feedback = {-75},
        .stereo = {90},
        .mix = {40},
        .throughZero = true,
        .isOn = false};
    CHECK(asHeard(f) == expected);
    CHECK(asHeard(Flanger{}) == HeardFlanger(Settings{}));
}

TEST_CASE("a track that does not go through flanger keeps its exact samples and zero sound-thread allocations occur")
{
    const Sound sound = tone(Wave::saw, 2, 480, -6, 30);
    FlangerEffect effect(usualRate);
    Tracks tracks(static_cast<int>(sound.size()));
    tracks.fillWithNoise(0.2f);
    tracks.put(2, sound);
    tracks.put(7, sound);
    Amounts amounts = allTracks(all);
    amounts[7] = {0};

    const Settings settings{.speed = {1.5f}, .depth = {80}, .feedback = {70}, .throughZero = true};
    const std::size_t before = allocationsOnThisThread();
    const int total = static_cast<int>(sound.size());
    for (int pos = 0; pos < total; pos += 128) {
        const int count = std::min(128, total - pos);
        effect.follow(settings, amounts);
        effect.letThrough(tracks.part(pos, count));
    }
    CHECK(allocationsOnThisThread() == before);
    CHECK(std::ranges::equal(tracks.left(7), sound));
    CHECK_FALSE(std::ranges::equal(tracks.left(2), sound));
}

TEST_CASE("flanger Delay 0.2 to 10 ms places static comb notches accurately at Depth 0%")
{
    // At static delay D ms and Mix 50%, Feedback 0%, a sine at f = 1/(2*D) cancels deeply while f = 1/D reinforces.
    const auto steadyRms = [&](double freqHz, float delayMs) {
        const int frames = static_cast<int>(0.15 * usualRate);
        Sound sine(static_cast<std::size_t>(frames), 0.0f);
        for (int i = 0; i < frames; ++i)
            sine[static_cast<std::size_t>(i)]
                = 0.5f * fullLevel * static_cast<float>(std::sin(2.0 * std::numbers::pi * freqHz * i / usualRate));
        const auto [outL, outR] = runStereo(
            sine, Settings{.depth = {0}, .delay = {delayMs}, .feedback = {0}, .stereo = {0}, .mix = {50}});
        return rmsOf(std::span(outL).last(static_cast<std::size_t>(frames / 2)));
    };

    // Delay = 0.2 ms -> first notch at 2500 Hz, peak at 5000 Hz.
    CHECK(steadyRms(2500.0, 0.2f) < 0.05 * steadyRms(5000.0, 0.2f));
    // Delay = 1.5 ms -> first notch at 333.33 Hz, peak at 666.67 Hz.
    CHECK(steadyRms(333.333, 1.5f) < 0.05 * steadyRms(666.667, 1.5f));
    // Delay = 10.0 ms -> first notch at 50 Hz, peak at 100 Hz.
    CHECK(steadyRms(50.0, 10.0f) < 0.05 * steadyRms(100.0, 10.0f));
}

TEST_CASE("positive feedback boosts even comb peaks while negative feedback creates hollow odd-harmonic comb")
{
    // Delay = 2.0 ms -> f_even = 500 Hz (1/D), f_odd = 250 Hz (1/(2*D)).
    const auto steadyRms = [&](double freqHz, float fb) {
        const int frames = static_cast<int>(0.25 * usualRate);
        Sound sine(static_cast<std::size_t>(frames), 0.0f);
        for (int i = 0; i < frames; ++i)
            sine[static_cast<std::size_t>(i)]
                = 0.25f * fullLevel * static_cast<float>(std::sin(2.0 * std::numbers::pi * freqHz * i / usualRate));
        const auto [outL, outR] = runStereo(
            sine, Settings{.depth = {0}, .delay = {2.0f}, .feedback = {fb}, .stereo = {0}, .mix = {50}});
        return rmsOf(std::span(outL).last(static_cast<std::size_t>(frames / 3)));
    };

    const double evenPos = steadyRms(500.0, 80.0f);
    const double evenNeg = steadyRms(500.0, -80.0f);
    const double oddPos = steadyRms(250.0, 80.0f);
    const double oddNeg = steadyRms(250.0, -80.0f);
    CHECK(evenPos > 3.0 * evenNeg);
    CHECK(oddNeg > 3.0 * oddPos);
}

TEST_CASE("through-zero dual-tape mode sweeps through exact zero delay with deep broadband cancellation")
{
    // Rich broadband saw wave swept slowly through zero with Mix 50% and Feedback 0%.
    const int frames = static_cast<int>(1.0 * usualRate);
    Sound saw(static_cast<std::size_t>(frames), 0.0f);
    for (int i = 0; i < frames; ++i) {
        const double phase = std::fmod(220.0 * static_cast<double>(i) / usualRate, 1.0);
        saw[static_cast<std::size_t>(i)] = 0.5f * fullLevel * static_cast<float>(2.0 * phase - 1.0);
    }
    const double inputRms = rmsOf(saw);

    const Settings tzSettings{.speed = {1.0f},
        .depth = {100},
        .delay = {1.5f},
        .feedback = {0},
        .stereo = {0},
        .mix = {50},
        .throughZero = true};
    const auto [tzL, tzR] = runStereo(saw, tzSettings);
    const auto [classicL, classicR] = runStereo(saw,
        Settings{.speed = {1.0f}, .depth = {100}, .delay = {1.5f}, .feedback = {0}, .stereo = {0}, .mix = {50}});

    // Find minimum short-window RMS during the sweep (ignoring initial 10 ms buffer fill).
    constexpr int window = 64;
    const int start = static_cast<int>(0.02 * usualRate);
    double tzMinRms = inputRms;
    double tzMaxRms = 0.0;
    double classicMinRms = inputRms;
    for (int pos = start; pos + window < frames; pos += 16) {
        const double rTz = rmsOf(std::span(tzL).subspan(static_cast<std::size_t>(pos), window));
        const double rCl = rmsOf(std::span(classicL).subspan(static_cast<std::size_t>(pos), window));
        tzMinRms = std::min(tzMinRms, rTz);
        tzMaxRms = std::max(tzMaxRms, rTz);
        classicMinRms = std::min(classicMinRms, rCl);
    }
    // Through-zero achieves deep broadband cancellation (> 26 dB dip) that classic single-line flanging cannot reach.
    CHECK(tzMinRms < 0.05 * inputRms);
    CHECK(tzMaxRms > 0.5 * inputRms);
    CHECK(tzMinRms < 0.25 * classicMinRms);
    CHECK(rmsDiff(tzL, classicL) > 0.05 * fullLevel);
}

TEST_CASE("stereo 0% gives identical L/R sweep while stereo 100% creates wide opposite-phase stereo motion")
{
    const Sound saw = tone(Wave::saw, 2, 480, -8, 100);
    const auto [monoL, monoR]
        = runStereo(saw, Settings{.speed = {1.0f}, .depth = {80}, .feedback = {60}, .stereo = {0}, .mix = {50}});
    const auto [wideL, wideR]
        = runStereo(saw, Settings{.speed = {1.0f}, .depth = {80}, .feedback = {60}, .stereo = {100}, .mix = {50}});

    CHECK(monoL == monoR);
    CHECK(rmsDiff(wideL, wideR) > 0.08 * fullLevel);
}

TEST_CASE("flanger feedback +-95% stays unconditionally bounded and decays cleanly across 44.1 to 192 kHz")
{
    for (const double rate : {44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0}) {
        for (const float fb : {-95.0f, 95.0f}) {
            for (const bool tz : {false, true}) {
                CAPTURE(rate);
                CAPTURE(fb);
                CAPTURE(tz);
                FlangerEffect effect(rate);
                const int driveFrames = static_cast<int>(0.12 * rate);
                const int tailFrames = static_cast<int>(1.5 * rate);
                const int total = driveFrames + tailFrames;
                Tracks tracks(total);
                for (int f = 0; f < driveFrames; ++f) {
                    const float x = f == 0
                        ? 8.0f * fullLevel
                        : 1.5f * fullLevel * static_cast<float>(std::sin(2.0 * std::numbers::pi * 333.0 * f / rate));
                    tracks.left(0)[static_cast<std::size_t>(f)] = x;
                    tracks.right(0)[static_cast<std::size_t>(f)] = x;
                }
                const Settings extreme{.speed = {3.5f},
                    .depth = {100},
                    .delay = {1.5f},
                    .feedback = {fb},
                    .stereo = {100},
                    .mix = {50},
                    .throughZero = tz};
                for (int pos = 0; pos < total; pos += 256) {
                    const int count = std::min(256, total - pos);
                    effect.follow(extreme, allTracks(all));
                    effect.letThrough(tracks.part(pos, count));
                }
                float peakAfterDrive = 0.0f;
                for (int f = driveFrames; f < total; ++f) {
                    const float sL = tracks.left(0)[static_cast<std::size_t>(f)];
                    const float sR = tracks.right(0)[static_cast<std::size_t>(f)];
                    REQUIRE(std::isfinite(sL));
                    REQUIRE(std::isfinite(sR));
                    peakAfterDrive = std::max({peakAfterDrive, std::abs(sL), std::abs(sR)});
                }
                for (int f = 0; f < driveFrames; ++f) {
                    REQUIRE(std::isfinite(tracks.left(0)[static_cast<std::size_t>(f)]));
                    REQUIRE(std::isfinite(tracks.right(0)[static_cast<std::size_t>(f)]));
                }
                CHECK(peakAfterDrive <= 2.2f * fullLevel);
                const std::span<const float> tailEnd = tracks.left(0).last(static_cast<std::size_t>(0.08 * rate));
                CHECK(rmsOf(tailEnd) < 1e-5);
                CHECK(effect.isSilent());
                CHECK(effect.isAtRest());
            }
        }
    }
}

TEST_CASE("ringing feedback tail is not hard-chopped and bypass reaches isSilent and isAtRest cleanly")
{
    const int driveFrames = static_cast<int>(0.15 * usualRate);
    const int tailFrames = static_cast<int>(1.6 * usualRate);
    const int total = driveFrames + tailFrames;
    Sound input(static_cast<std::size_t>(total), 0.0f);
    for (int f = 0; f < driveFrames; ++f)
        input[static_cast<std::size_t>(f)]
            = 0.8f * fullLevel * static_cast<float>(std::sin(2.0 * std::numbers::pi * 250.0 * f / usualRate));

    // Ringing feedback tail decays smoothly past 250 ms without a hard chop.
    const Settings resonant{.depth = {0}, .delay = {4.0f}, .feedback = {95}, .stereo = {0}, .mix = {50}};
    const auto [outL, outR] = runStereo(input, resonant);
    const auto peakAt = [&](int startMs, int widthMs) {
        const int start = driveFrames + static_cast<int>(startMs * usualRate / 1000);
        const int end = std::min(start + static_cast<int>(widthMs * usualRate / 1000), total);
        float most = 0.0f;
        for (int f = start; f < end; ++f)
            most = std::max(most, std::abs(outL[static_cast<std::size_t>(f)]) / fullLevel);
        return most;
    };
    CHECK(peakAt(250, 50) > 1e-3f); // Still ringing smoothly past 250 ms.
    float prev = peakAt(0, 50);
    for (int ms = 50; ms <= 1500; ms += 50) {
        const float p = peakAt(ms, 50);
        CHECK(p <= prev * 1.05f + 1e-6f);
        prev = p;
    }
    CHECK(peakAt(1500, 50) < 1e-4f);

    // Bypassing while ringing loudly at +95% feedback fades smoothly and reaches isSilent/isAtRest without hanging.
    FlangerEffect effect(usualRate);
    Tracks tracks(static_cast<int>(0.3 * usualRate));
    tracks.put(0, Sound(input.begin(), input.begin() + static_cast<std::ptrdiff_t>(0.3 * usualRate)));
    const int bypassAt = static_cast<int>(0.15 * usualRate);
    for (int pos = 0; pos < tracks.frames; pos += 64) {
        const int count = std::min(64, tracks.frames - pos);
        if (pos < bypassAt)
            effect.follow(resonant, allTracks(all));
        else
            effect.leave();
        effect.letThrough(tracks.part(pos, count));
    }
    CHECK(effect.isSilent());
    CHECK(effect.isAtRest());
}

TEST_CASE("flanger is bit-identical across variable block sizes 512, 73, and 17 in classic and through-zero modes")
{
    const Sound saw = tone(Wave::saw, 2, 480, -8, 80);
    for (const bool tz : {false, true}) {
        CAPTURE(tz);
        const Settings settings{.speed = {1.75f},
            .depth = {85},
            .delay = {2.2f},
            .feedback = {-70},
            .stereo = {75},
            .mix = {50},
            .throughZero = tz};
        const auto [l512, r512] = runStereo(saw, settings, 512);
        const auto [l73, r73] = runStereo(saw, settings, 73);
        const auto [l17, r17] = runStereo(saw, settings, 17);
        CHECK(l73 == l512);
        CHECK(r73 == r512);
        CHECK(l17 == l512);
        CHECK(r17 == r512);
    }
}

TEST_CASE("flanger in WhenNeeded stays null until makeRoomFor allocates it")
{
    EffectRack::Passage passage(usualRate);
    CHECK(passage.flanger.get() == nullptr);
    CHECK(passage.isSilent());
    CHECK(passage.isAtRest());
    passage.makeFlanger(usualRate, true);
    CHECK(passage.flanger.get() != nullptr);
    CHECK(passage.isSilent());
    CHECK(passage.isAtRest());
}

TEST_CASE("strip and Master Mix links two-way with Flanger Mix with zero double dry/wet blend")
{
    const Sound saw = tone(Wave::saw, 2, 480, -8, 60);
    const Flanger flanger{.speed = FlangerSpeed{120},
        .depth = FlangerDepth{80},
        .delay = FlangerDelay{15},
        .feedback = FlangerFeedback{60},
        .stereo = FlangerStereo{0},
        .mix = FlangerMix{50},
        .throughZero = false};

    // Direct FlangerEffect at Mix 50% with full track amount (1.0).
    FlangerEffect direct(usualRate, Limiter::ceiling, true);
    Tracks directTracks(static_cast<int>(saw.size()));
    directTracks.put(0, saw);
    for (int pos = 0; pos < directTracks.frames; pos += 128) {
        const int count = std::min(128, directTracks.frames - pos);
        direct.follow(asHeard(flanger), allTracks(all), usualRate / 8.0);
        direct.letThrough(directTracks.part(pos, count));
    }

    // Same Flanger on Master via EffectChain (where stripMixOf(HeardFlanger) must be 100 so Mix is applied once).
    EffectChain chain(usualRate, 128, Limiter::ceiling, Rack::master);
    const MasterPlaces master{flanger};
    chain.makeRoomFor(master);
    const HeardMaster heardMaster = chainOf(master);
    Tracks chainTracks(static_cast<int>(saw.size()));
    chainTracks.put(0, saw);
    for (int pos = 0; pos < chainTracks.frames; pos += 128) {
        const int count = std::min(128, chainTracks.frames - pos);
        chain.letThrough(chainTracks.part(pos, count)[0], heardMaster, usualRate / 8.0);
    }

    CHECK(std::ranges::equal(chainTracks.left(0), directTracks.left(0)));
    CHECK(std::ranges::equal(chainTracks.right(0), directTracks.right(0)));
}

TEST_CASE("FX 1-8 Send with through-zero flanger aligns dry tracks to the reference delay for cancellation")
{
    // On FX 2 Send with Mix = 100% and Feedback = 0%, Through-Zero returns -wet(t - T_var).
    // With latency alignment in EffectRack + GroupEffects, dry(t - T_ref) + (-wet(t - T_var)) cancels at the crossing.
    Song song;
    song.effects.fill(NoEffect{});
    song.effects[1] = Flanger{.speed = FlangerSpeed{100},
        .depth = FlangerDepth{100},
        .delay = FlangerDelay{15},
        .feedback = FlangerFeedback{0},
        .stereo = FlangerStereo{0},
        .mix = FlangerMix{100},
        .throughZero = true};
    song.effectsTurnedAround[1] = true;
    song.tracks[0].sends[1] = Volume{100};
    song.tracks[0].volume = Volume{100};
    song.masterVolume = Volume{100};

    CHECK(EffectRack::framesLate(rackOf(song), usualRate) == FlangerEffect::throughZeroDelayFrames(usualRate));

    Mixer mixer(usualRate, 256, Limiting::byCaller);
    mixer.makeRoomFor(song);

    const int total = static_cast<int>(1.0 * usualRate);
    Tracks tracks(total);
    Tracks earlier(total);
    Sound outL(static_cast<std::size_t>(total), 0.0f);
    Sound outR(static_cast<std::size_t>(total), 0.0f);
    for (int i = 0; i < total; ++i) {
        const double phase = std::fmod(220.0 * static_cast<double>(i) / usualRate, 1.0);
        const float sample = 0.5f * fullLevel * static_cast<float>(2.0 * phase - 1.0);
        tracks.left(0)[static_cast<std::size_t>(i)] = sample;
        tracks.right(0)[static_cast<std::size_t>(i)] = sample;
    }

    MixSettings mixSettings{.faders = fadersOf(song),
        .rack = rackOf(song),
        .stepFrames = usualRate / 8.0,
        .masterEffects = chainOf(song.masterEffects),
        .groupEffects = groupEffectsOf(song)};
    for (int pos = 0; pos < total; pos += 256) {
        const int count = std::min(256, total - pos);
        const StereoBlock out{std::span(outL).subspan(static_cast<std::size_t>(pos), static_cast<std::size_t>(count)),
            std::span(outR).subspan(static_cast<std::size_t>(pos), static_cast<std::size_t>(count))};
        mixer.mix(mixSettings, tracks.part(pos, count), earlier.part(pos, count), out);
    }

    constexpr int window = 64;
    const int start = static_cast<int>(0.03 * usualRate);
    double minRms = 1.0;
    double maxRms = 0.0;
    for (int pos = start; pos + window < total; pos += 16) {
        const double r = rmsOf(std::span(outL).subspan(static_cast<std::size_t>(pos), window));
        minRms = std::min(minRms, r);
        maxRms = std::max(maxRms, r);
    }
    CHECK(maxRms > 0.05);
    CHECK(minRms < 0.05 * maxRms);
}

TEST_CASE("through zero adds its reference delay once per active strip and Master pedal")
{
    Song song;
    for (double rate : {44100., 48000., 96000., 192000.}) {
        Mixer mixer(rate, 128, Limiting::byCaller);
        song.trackGroups[0].effects[0] = Flanger{.throughZero = true};
        song.trackGroups[1].effects[0] = Flanger{.throughZero = true};
        song.masterEffects[0] = Flanger{.throughZero = true};
        song.masterEffects[1] = Flanger{.throughZero = true, .isOn = false};
        song.masterEffects[2] = Flanger{};
        CHECK(mixer.delayFrames(rackOf(song), groupEffectsOf(song), chainOf(song.masterEffects))
            == 2 * FlangerEffect::throughZeroDelayFrames(rate));
    }
}

TEST_CASE("a flanger bypassed at zero Mix releases the tracks")
{
    FlangerEffect effect(usualRate);
    Tracks tracks(1024);
    effect.follow(Settings{.mix = {0}}, onlyTrack(0));
    effect.arrive();
    effect.letThrough(tracks.blocks());
    effect.leave();
    effect.letThrough(tracks.blocks());
    CHECK_FALSE(effect.isAnyUsed());
    CHECK(effect.isAtRest());
}
