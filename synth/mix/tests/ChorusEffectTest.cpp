#include "synth/mix/ChorusEffect.h"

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
#include <utility>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::throughtracks;

namespace {

struct Settings {
    bool sync = false;
    ChorusSteps steps{16};
    HeardValue speed{0.6f};
    HeardValue depth{45};
    HeardValue voices{3};
    HeardValue stereo{75};
    HeardValue cleanBass{0};
    bool warm = false;
    HeardValue mix{50};
    bool isOn = true;

    operator HeardChorus() const
    {
        return {.sync = sync,
            .steps = steps,
            .speed = speed,
            .depth = depth,
            .voices = voices,
            .stereo = stereo,
            .cleanBass = cleanBass,
            .warm = warm,
            .mix = mix,
            .isOn = isOn};
    }
};

struct StereoSound {
    Sound left;
    Sound right;
};

StereoSound runStereo(const Sound& inLeft,
    const Sound& inRight,
    const Settings& settings,
    double rate = usualRate,
    int blockSize = 128,
    float amount = all)
{
    REQUIRE(inLeft.size() == inRight.size());
    ChorusEffect effect(rate);
    const auto total = static_cast<int>(inLeft.size());
    Tracks tracks(total);
    std::ranges::copy(inLeft, tracks.left(0).begin());
    std::ranges::copy(inRight, tracks.right(0).begin());
    const Amounts amounts = allTracks(amount);
    for (int pos = 0; pos < total; pos += blockSize) {
        const int count = std::min(blockSize, total - pos);
        effect.follow(settings, amounts, rate / 8.0);
        effect.letThrough(tracks.part(pos, count));
    }
    return {Sound(tracks.left(0).begin(), tracks.left(0).end()),
        Sound(tracks.right(0).begin(), tracks.right(0).end())};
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

/// Share of energy at `freqHz` (normalized DFT bin projection).
double energyAt(std::span<const float> sound, double freqHz, double rate)
{
    const std::size_t n = sound.size();
    double re = 0;
    double im = 0;
    for (std::size_t i = 0; i < n; ++i) {
        const double phase = 2.0 * std::numbers::pi * freqHz * static_cast<double>(i) / rate;
        re += static_cast<double>(sound[i]) * std::cos(phase);
        im += static_cast<double>(sound[i]) * std::sin(phase);
    }
    return 2.0 * (re * re + im * im) / static_cast<double>(n * n);
}

Sound sineWave(double freqHz, double seconds, double rate = usualRate, float amplitude = 0.5f * fullLevel)
{
    const auto frames = static_cast<std::size_t>(std::lround(seconds * rate));
    Sound s(frames);
    for (std::size_t i = 0; i < frames; ++i)
        s[i] = amplitude * static_cast<float>(std::sin(2.0 * std::numbers::pi * freqHz * static_cast<double>(i) / rate));
    return s;
}

} // namespace

TEST_CASE("chorus hears its sliders as the song has them, and speed in hertz")
{
    const Chorus c{.sync = true,
        .steps = ChorusSteps{32},
        .speed = ChorusSpeed{125},
        .depth = ChorusDepth{65},
        .voices = ChorusVoices{6},
        .stereo = ChorusStereo{90},
        .cleanBass = ChorusBass{150},
        .warm = true,
        .mix = ChorusMix{80},
        .isOn = false};
    const HeardChorus heard{.sync = true,
        .steps = ChorusSteps{32},
        .speed = {1.25f},
        .depth = {65},
        .voices = {6},
        .stereo = {90},
        .cleanBass = {150},
        .warm = true,
        .mix = {80},
        .isOn = false};
    CHECK(asHeard(c) == heard);
    CHECK(asHeard(Chorus{}) == HeardChorus(Settings{}));
}

TEST_CASE("a track that does not go through chorus keeps its exact samples, and processing never allocates")
{
    const Sound sound = tone(Wave::saw, 2, 480, -6, 20);
    ChorusEffect effect(usualRate);
    Tracks tracks(static_cast<int>(sound.size()));
    tracks.fillWithNoise(0.2f);
    tracks.put(2, sound);
    tracks.put(7, sound);
    Amounts amounts = allTracks(all);
    amounts[7] = {0};

    const Settings settings{.speed = {1.2f}, .depth = {60}, .voices = {5}, .stereo = {100}, .cleanBass = {150},
        .warm = true, .mix = {50}};
    const std::size_t before = allocationsOnThisThread();
    const int total = static_cast<int>(sound.size());
    for (int pos = 0; pos < total; pos += 128) {
        const int count = std::min(128, total - pos);
        effect.follow(settings, amounts);
        effect.letThrough(tracks.part(pos, count));
    }
    CHECK(allocationsOnThisThread() == before);
    CHECK(std::ranges::equal(tracks.left(7), sound));
    CHECK(std::ranges::equal(tracks.right(7), sound));
    CHECK_FALSE(std::ranges::equal(tracks.left(2), sound));
}

TEST_CASE("voices 1 through 8 each produce distinct chorus texture and scale cleanly without clipping")
{
    const Sound saw = tone(Wave::saw, 2, 480, -8, 60);
    std::vector<StereoSound> outputs;
    for (int v = 1; v <= 8; ++v) {
        CAPTURE(v);
        const Settings s{.speed = {0.8f}, .depth = {55}, .voices = {static_cast<float>(v)}, .stereo = {80}, .mix = {50}};
        StereoSound out = runStereo(saw, saw, s);
        const double outRms = rmsOf(std::span(out.left).last(out.left.size() / 2));
        const double inRms = rmsOf(std::span(saw).last(saw.size() / 2));
        CHECK(outRms > 0.55 * inRms);
        CHECK(outRms < 1.65 * inRms);
        outputs.push_back(std::move(out));
    }
    // 1 vs 2 vs 3 vs 8 voices all differ audibly.
    CHECK(rmsDiff(outputs[0].left, outputs[1].left) > 0.01);
    CHECK(rmsDiff(outputs[1].left, outputs[2].left) > 0.01);
    CHECK(rmsDiff(outputs[2].left, outputs[7].left) > 0.01);
}

TEST_CASE("mix 100% is pure wet pitch vibrato with zero dry leakage, and mix 0% passes dry bit-exactly")
{
    const Sound tone440 = sineWave(440.0, 1.0);
    const StereoSound dryOut = runStereo(tone440, tone440, Settings{.voices = {1}, .stereo = {0}, .mix = {0}});
    CHECK(dryOut.left == tone440);
    CHECK(dryOut.right == tone440);

    // At 100% Mix with 1 voice and strong vibrato modulation (5 Hz, depth 70%), carrier energy shifts into FM sidebands
    // (no dry 440 Hz leakage adding a beating comb envelope).
    const StereoSound vibrato = runStereo(
        tone440, tone440, Settings{.speed = {5.0f}, .depth = {70}, .voices = {1}, .stereo = {0}, .mix = {100}});
    const std::span<const float> steady = std::span(vibrato.left).last(vibrato.left.size() * 3 / 4);
    const double totalEnergy = rmsOf(steady) * rmsOf(steady);
    const double carrierEnergy = energyAt(steady, 440.0, usualRate);
    // Pure pitch vibrato has nearly constant amplitude envelope (unlike 50% mix which amplitude-modulates via comb).
    const StereoSound chorus50 = runStereo(
        tone440, tone440, Settings{.speed = {5.0f}, .depth = {70}, .voices = {1}, .stereo = {0}, .mix = {50}});
    const auto envelopeVariation = [](std::span<const float> s) {
        double minRms = 1e9;
        double maxRms = 0.0;
        constexpr std::size_t win = 1024;
        for (std::size_t pos = s.size() / 4; pos + win <= s.size(); pos += win) {
            const double r = rmsOf(s.subspan(pos, win));
            minRms = std::min(minRms, r);
            maxRms = std::max(maxRms, r);
        }
        return (maxRms - minRms) / std::max(maxRms, 1e-9);
    };
    CHECK(carrierEnergy < 0.35 * totalEnergy); // Strong pitch modulation moved energy out of the dry carrier.
    CHECK(envelopeVariation(vibrato.left) < 0.10); // Constant amplitude = no dry comb cancellation!
    CHECK(envelopeVariation(chorus50.left) > 0.30); // 50% mix produces classic comb amplitude motion.
}

TEST_CASE("stereo 0% gives identical L and R on mono input while stereo 100% creates wide stereo spread")
{
    const Sound saw = tone(Wave::saw, 2, 480, -8, 80);
    for (const int voices : {1, 2, 3, 8}) {
        CAPTURE(voices);
        const StereoSound mono = runStereo(
            saw, saw, Settings{.speed = {1.1f}, .depth = {60}, .voices = {static_cast<float>(voices)}, .stereo = {0}});
        CHECK(mono.left == mono.right);

        const StereoSound wide = runStereo(
            saw, saw, Settings{.speed = {1.1f}, .depth = {60}, .voices = {static_cast<float>(voices)}, .stereo = {100}});
        const std::span<const float> wideL = std::span(wide.left).last(wide.left.size() / 2);
        const std::span<const float> wideR = std::span(wide.right).last(wide.right.size() / 2);
        CHECK(rmsDiff(wideL, wideR) > 0.04);
    }
}

TEST_CASE("clean bass at 150 Hz keeps 60 Hz sub-bass mono and unmodulated while 2 kHz highs get full stereo chorus")
{
    // Stereo 60 Hz sub-bass (L and R slightly different) + mono 2 kHz highs.
    const Sound subL = sineWave(60.0, 1.0, usualRate, 0.5f * fullLevel);
    const Sound subR = sineWave(60.0, 1.0, usualRate, 0.25f * fullLevel);
    const Settings splitOn{
        .speed = {2.0f}, .depth = {80}, .voices = {4}, .stereo = {100}, .cleanBass = {150}, .mix = {100}};

    const StereoSound subOut = runStereo(subL, subR, splitOn);
    const std::span<const float> subSteadyL = std::span(subOut.left).last(subOut.left.size() / 2);
    const std::span<const float> subSteadyR = std::span(subOut.right).last(subOut.right.size() / 2);
    // Lows below 150 Hz stay mono (L ~= R) and unmodulated (energy remains concentrated at 60 Hz).
    CHECK(rmsDiff(subSteadyL, subSteadyR) < 0.03 * rmsOf(subSteadyL));
    const double subTotal = rmsOf(subSteadyL) * rmsOf(subSteadyL);
    const double subAt60 = energyAt(subSteadyL, 60.0, usualRate);
    CHECK(subAt60 > 0.90 * subTotal);

    // Highs at 2 kHz stay strongly stereo-chorused with wide L-R difference.
    const Sound high = sineWave(2000.0, 1.0, usualRate, 0.5f * fullLevel);
    const StereoSound highOut = runStereo(high, high, splitOn);
    const std::span<const float> highSteadyL = std::span(highOut.left).last(highOut.left.size() / 2);
    const std::span<const float> highSteadyR = std::span(highOut.right).last(highOut.right.size() / 2);
    CHECK(rmsDiff(highSteadyL, highSteadyR) > 0.25 * rmsOf(highSteadyL));
}

TEST_CASE("warm rolls off high frequencies on wet voices only and leaves dry highs untouched")
{
    const Sound high10k = sineWave(10000.0, 0.5, usualRate, 0.4f * fullLevel);
    const Sound mid400 = sineWave(400.0, 0.5, usualRate, 0.4f * fullLevel);

    // At 100% Mix, Warm cuts 10 kHz strongly while preserving 400 Hz.
    const StereoSound cleanWetHigh = runStereo(high10k, high10k, Settings{.depth = {20}, .warm = false, .mix = {100}});
    const StereoSound warmWetHigh = runStereo(high10k, high10k, Settings{.depth = {20}, .warm = true, .mix = {100}});
    const double cleanHighRms = rmsOf(std::span(cleanWetHigh.left).last(cleanWetHigh.left.size() / 2));
    const double warmHighRms = rmsOf(std::span(warmWetHigh.left).last(warmWetHigh.left.size() / 2));
    CHECK(warmHighRms < 0.35 * cleanHighRms); // > 9 dB rolloff at 10 kHz.

    const StereoSound cleanWetMid = runStereo(mid400, mid400, Settings{.depth = {20}, .warm = false, .mix = {100}});
    const StereoSound warmWetMid = runStereo(mid400, mid400, Settings{.depth = {20}, .warm = true, .mix = {100}});
    const double cleanMidRms = rmsOf(std::span(cleanWetMid.left).last(cleanWetMid.left.size() / 2));
    const double warmMidRms = rmsOf(std::span(warmWetMid.left).last(warmWetMid.left.size() / 2));
    CHECK(warmMidRms > 0.85 * cleanMidRms); // Midrange stays intact.

    // At 0% Mix, Warm has zero effect on the dry signal.
    const StereoSound warmDryHigh = runStereo(high10k, high10k, Settings{.depth = {20}, .warm = true, .mix = {0}});
    CHECK(warmDryHigh.left == high10k);
    CHECK(warmDryHigh.right == high10k);
}

TEST_CASE("chorus is bit-identical across 512, 73, and 17 frame blocks and stays bounded and clean from 44.1 to 192 kHz")
{
    const Sound saw = tone(Wave::saw, 2, 480, -8, 40);
    const Settings active{.speed = {1.5f}, .depth = {70}, .voices = {6}, .stereo = {85}, .cleanBass = {160},
        .warm = true, .mix = {65}};
    const StereoSound by512 = runStereo(saw, saw, active, usualRate, 512);
    const StereoSound by73 = runStereo(saw, saw, active, usualRate, 73);
    const StereoSound by17 = runStereo(saw, saw, active, usualRate, 17);
    CHECK(by73.left == by512.left);
    CHECK(by73.right == by512.right);
    CHECK(by17.left == by512.left);
    CHECK(by17.right == by512.right);

    for (const double rate : {44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0}) {
        CAPTURE(rate);
        ChorusEffect effect(rate);
        const int driveFrames = static_cast<int>(0.15 * rate);
        const int restFrames = static_cast<int>(0.45 * rate);
        Tracks tracks(driveFrames + restFrames);
        for (int f = 0; f < driveFrames; ++f) {
            const float x = 0.6f * fullLevel * static_cast<float>(std::sin(2.0 * std::numbers::pi * 330.0 * f / rate));
            tracks.left(0)[static_cast<std::size_t>(f)] = x;
            tracks.right(0)[static_cast<std::size_t>(f)] = x;
        }
        const Amounts amounts = allTracks(all);
        const int total = driveFrames + restFrames;
        for (int pos = 0; pos < total; pos += 256) {
            const int count = std::min(256, total - pos);
            effect.follow(active, amounts, rate / 8.0);
            effect.letThrough(tracks.part(pos, count));
        }
        float peak = 0.0f;
        for (const float s : tracks.left(0)) {
            REQUIRE(std::isfinite(s));
            peak = std::max(peak, std::abs(s));
        }
        CHECK(peak < 2.5f * fullLevel);
        CHECK(rmsOf(tracks.left(0).last(static_cast<std::size_t>(0.1 * rate))) < 1e-6);
        CHECK(effect.isSilent());
        CHECK(effect.isAtRest());
    }
}

TEST_CASE("chorus tail decays smoothly without hard-chop clicks and reaches rest cleanly after bypass")
{
    const int driveFrames = static_cast<int>(0.12 * usualRate);
    const int tailFrames = static_cast<int>(0.35 * usualRate);
    const Sound input = [&] {
        Sound s(static_cast<std::size_t>(driveFrames + tailFrames), 0.0f);
        for (int f = 0; f < driveFrames; ++f)
            s[static_cast<std::size_t>(f)]
                = 0.5f * fullLevel * static_cast<float>(std::sin(2.0 * std::numbers::pi * 330.0 * f / usualRate));
        return s;
    }();
    const Settings settings{.speed = {1.0f}, .depth = {80}, .voices = {8}, .stereo = {100}, .cleanBass = {150},
        .warm = true, .mix = {100}};

    ChorusEffect effect(usualRate);
    Tracks tracks(driveFrames + tailFrames);
    tracks.put(0, input);
    const Amounts amounts = allTracks(all);
    for (int pos = 0; pos < tracks.frames; pos += 128) {
        const int count = std::min(128, tracks.frames - pos);
        effect.follow(settings, amounts);
        effect.letThrough(tracks.part(pos, count));
    }
    CHECK(effect.isSilent());
    CHECK(effect.isAtRest());
    // No hard jump after the delay line finishes draining (> 25 ms after drive).
    float worstLateStep = 0.0f;
    const auto checkFrom = static_cast<std::size_t>(driveFrames + static_cast<int>(0.03 * usualRate));
    for (std::size_t i = checkFrom; i < tracks.left(0).size(); ++i)
        worstLateStep = std::max(worstLateStep, std::abs(tracks.left(0)[i] - tracks.left(0)[i - 1]) / fullLevel);
    CHECK(worstLateStep < 1e-3f);

    // Bypass (leave()) also reaches silent and at-rest promptly after its 20 ms fade.
    ChorusEffect bypassed(usualRate);
    Tracks bypassTracks(static_cast<int>(0.25 * usualRate));
    for (int f = 0; f < bypassTracks.frames; ++f) {
        const float x = 0.4f * fullLevel * static_cast<float>(std::sin(2.0 * std::numbers::pi * 440.0 * f / usualRate));
        bypassTracks.left(0)[static_cast<std::size_t>(f)] = x;
        bypassTracks.right(0)[static_cast<std::size_t>(f)] = x;
    }
    const int leaveAt = static_cast<int>(0.05 * usualRate);
    for (int pos = 0; pos < bypassTracks.frames; pos += 64) {
        const int count = std::min(64, bypassTracks.frames - pos);
        if (pos < leaveAt)
            bypassed.follow(settings, amounts);
        else
            bypassed.leave();
        bypassed.letThrough(bypassTracks.part(pos, count));
    }
    CHECK_FALSE(bypassed.isAnyUsed());
    CHECK(bypassed.isSilent());
    CHECK(bypassed.isAtRest());
}

TEST_CASE("chorus in WhenNeeded stays null until makeRoomFor allocates it, and strip Mix does not double-blend")
{
    EffectRack::Passage passage(usualRate);
    CHECK(passage.chorus.get() == nullptr);
    CHECK(passage.isSilent());
    CHECK(passage.isAtRest());
    passage.makeChorus(usualRate, 1);
    CHECK(passage.chorus.get() != nullptr);
    CHECK(passage.chorus.get()->trackLimit() == 1);
    CHECK(passage.isSilent());
    CHECK(passage.isAtRest());

    // Master/strip EffectChain applies Chorus::mix once (no double dry/wet blend).
    const Chorus halfChorus{.depth = ChorusDepth{65}, .voices = ChorusVoices{4}, .mix = ChorusMix{40}};
    const Sound input = tone(Wave::saw, 2, 480, -8, 30);
    EffectChain chain(usualRate, 256, fullLevel, Rack::master);
    const MasterPlaces places{halfChorus};
    chain.makeRoomFor(places);
    const HeardMaster heard = chainOf(places);

    Sound chainLeft = input;
    Sound chainRight = input;
    const auto total = static_cast<int>(input.size());
    for (int pos = 0; pos < total; pos += 128) {
        const int count = std::min(128, total - pos);
        chain.letThrough(StereoBlock{chainLeft, chainRight}.part(pos, count), heard, usualRate / 8.0);
    }

    const StereoSound direct = runStereo(input, input,
        Settings{.depth = {65}, .voices = {4}, .mix = {40}}, usualRate, 128);
    CHECK(chainLeft == direct.left);
    CHECK(chainRight == direct.right);
}

TEST_CASE("Chorus Clean bass leaves both dry channels untouched")
{
    const Sound left = sineWave(60, 0.2);
    const Sound right(left.size());
    const auto out = runStereo(left, right, Settings{.cleanBass = {150}, .mix = {0}});
    CHECK(out.left == left);
    CHECK(out.right == right);
}
