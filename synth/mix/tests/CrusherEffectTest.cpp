#include "synth/mix/CrusherEffect.h"

#include "synth/mix/Headroom.h"
#include "synth/mix/tests/ThroughTracks.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <functional>
#include <limits>
#include <numbers>
#include <random>
#include <span>
#include <utility>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::throughtracks;

namespace {

constexpr float allBits = CrusherBits::highest;
constexpr float fullRate = CrusherRate::highest;

/// A test names only the settings that it is about.
struct Settings {
    HeardValue bits{4};
    HeardValue rate{8000};
    HeardValue jitter{0};
    HeardValue tone{70};
    HeardValue cleanBass{0};
    HeardValue volume{0};

    operator HeardCrusher() const
    {
        return {.bits = bits,
            .rate = rate,
            .jitter = jitter,
            .tone = tone,
            .cleanBass = cleanBass,
            .volume = volume};
    }
};

void run(CrusherEffect& effect, Tracks& tracks, const Settings& settings, const Amounts& amounts)
{
    run(effect, tracks, [&](int) { effect.follow(settings, amounts); });
}

Sound afterwards(const Sound& sound, const std::function<void(CrusherEffect&, int)>& follow, double rate = usualRate)
{
    return soundThrough(sound, follow, rate);
}

Sound afterwards(const Sound& sound, const Settings& settings, float amount = all, double rate = usualRate)
{
    const auto follow = [&](CrusherEffect& effect, int) { effect.follow(settings, allTracks(amount)); };
    return afterwards(sound, follow, rate);
}

/// How far each sample is from the one before, as a share of the loudest one. Leaves out what is no jump.
std::vector<double> jumpsIn(std::span<const float> sound)
{
    const float most = loudest(sound);
    std::vector<double> jumps;
    for (std::size_t frame = 1; frame < sound.size(); ++frame)
        if (const double jump = std::abs(sound[frame] - sound[frame - 1]) / most; jump > 0.01)
            jumps.push_back(jump);
    return jumps;
}

} // namespace

TEST_CASE("the crusher hears its sliders as the song has them, and the volume in whole decibels")
{
    const Crusher crusher{.bits{3}, .rate{4500}, .jitter{45}, .tone{30}, .cleanBass = CrusherBass{250},
        .volume{-7}, .isOn = false};
    const HeardCrusher heard{.bits = {3}, .rate = {4500}, .jitter = {45}, .tone = {30}, .cleanBass = {250},
        .volume = {-3.5f}, .isOn = false};
    CHECK(asHeard(crusher) == heard);
    CHECK(asHeard(Crusher{}) == HeardCrusher(Settings{}));
}

TEST_CASE("the rates of the crusher go up in small steps, and those of old consoles are among them")
{
    CHECK(crusherHertz.front() == 1000);
    CHECK(crusherHertz.back() == 48000);
    for (std::size_t place = 1; place < crusherHertz.size(); ++place) {
        CAPTURE(crusherHertz[place]);
        const double step = static_cast<double>(crusherHertz[place]) / crusherHertz[place - 1];
        CHECK(step > 1.03);
        CHECK(step < 1.101);
    }
    for (const int hertz : {8000, 11000, 16000, 22000, 32000})
        CHECK(std::ranges::count(crusherHertz, hertz) == 1);
    CHECK(nearestCrusherHertz(8000) == 8000);
    CHECK(nearestCrusherHertz(8240) == 8000);
    CHECK(nearestCrusherHertz(8260) == 8500);
}

TEST_CASE("a track that does not go through the crusher keeps its exact samples, and the others do not hear it")
{
    const Sound sound = tone(Wave::saw, 2, 480, -6, 20);
    const auto tracksWith = [&](float levelOfOthers) {
        CrusherEffect effect(usualRate);
        Tracks tracks(static_cast<int>(sound.size()));
        tracks.fillWithNoise(levelOfOthers);
        tracks.put(2, sound);
        tracks.put(7, sound);
        Amounts amounts = allTracks(all);
        amounts[7] = {0};
        run(effect, tracks, Settings{}, amounts);
        CHECK(std::ranges::equal(tracks.left(7), sound));
        return Sound(tracks.left(2).begin(), tracks.left(2).end());
    };
    CHECK(tracksWith(0) == tracksWith(1));
}

TEST_CASE("with Bits and Rate at their highest, the crusher leaves every sample exactly as it was")
{
    Tracks before(4800);
    before.fillWithNoise(0.7f);
    for (const double rate : {44100.0, 48000.0, 96000.0})
        for (const float bright : {0.0f, 100.0f})
            for (const float amount : {0.3f, all}) {
                CrusherEffect effect(rate);
                Tracks tracks(before.frames);
                tracks.fillWithNoise(0.7f);
                const Settings highest{.bits{allBits}, .rate{fullRate}, .tone{bright}, .cleanBass{200}};
                run(effect, tracks, highest, allTracks(amount));
                CHECK(tracks.everything() == before.everything());
            }

    SUBCASE("also soon after they were somewhere else")
    {
        const Sound sound = tone(Wave::saw, 2, 480, -6, 20);
        const Sound after = afterwards(sound, [](CrusherEffect& effect, int frame) {
            const bool isAfter = frame >= 4800;
            effect.follow(
                Settings{.bits{isAfter ? allBits : 3.0f}, .rate{isAfter ? fullRate : 3600.0f}}, allTracks(all));
        });
        CHECK_FALSE(std::ranges::equal(std::span(after).first(4800), std::span(sound).first(4800)));
        CHECK(std::ranges::equal(std::span(after).subspan(4800 + 960), std::span(sound).subspan(4800 + 960)));
    }
    SUBCASE("and Volume still counts")
    {
        const Sound sound = tone(Wave::sine, 2, 480, -6);
        const Sound after = afterwards(sound, {.bits{allBits}, .rate{fullRate}, .tone{0}, .volume{6}});
        CHECK(loudnessOf(after) - loudnessOf(sound) == doctest::Approx(6).epsilon(0.005));
    }
}

TEST_CASE("a sound that is held has the tones of its Rate and no others, at every sample rate")
{
    struct Case {
        int hertz;
        int hundreds; // Of the note, in hertz.
    };
    for (const double rate : {44100.0, 48000.0, 96000.0})
        for (const auto [hertz, hundreds] : {Case{1000, 3}, {3800, 3}, {8000, 3}, {8000, 23}, {11000, 31}, {27000, 31},
                 {42000, 31}}) {
            const int stretch = static_cast<int>(rate / 100);
            const Sound note = tone(Wave::sine, hundreds, stretch, -6);
            const Settings settings{.bits{allBits}, .rate{static_cast<float>(hertz)}, .tone{100}};
            const Sound after = afterwards(note, settings, all, rate);
            const auto tones = tonesOf(after, stretch);
            const double level = std::abs(tonesOf(note, stretch).at(static_cast<std::size_t>(hundreds)));

            // Each sample stays until the next one. So a tone comes back around each multiple of the rate.
            std::vector<std::complex<double>> ideal(tones.size());
            for (int times = -100; times <= 100; ++times) {
                const int number = std::abs(times * hertz / 100 + hundreds);
                const double turn = std::numbers::pi * 100 * number / hertz;
                if (static_cast<std::size_t>(number) < ideal.size())
                    ideal[static_cast<std::size_t>(number)] += level * std::abs(std::sin(turn) / turn);
            }
            double worst = 0;
            for (std::size_t number = 1; number < 120; ++number) // Up to 12 kHz.
                worst = std::max(worst, std::abs(std::abs(tones[number]) - std::abs(ideal[number])) / level);
            MESSAGE("values: ", hertz, " Hz in ", rate, " Hz, a note of ", 100 * hundreds, " Hz: ", inDecibels(worst));
            CAPTURE(rate);
            CAPTURE(hertz);
            CAPTURE(hundreds);
            CHECK(inDecibels(worst) < -35);
        }
}

TEST_CASE("Jitter turns the false tones of Rate into a soft noise, and the note stays as it was")
{
    constexpr int note = 1000;
    const Sound sound = tone(Wave::sine, note / 100, 480, -6, 200);
    const auto levelIn = [](const Sound& heard, int hertz) {
        const auto second = std::span(heard).last(static_cast<std::size_t>(usualRate));
        std::complex<double> sum;
        for (std::size_t frame = 0; frame < second.size(); ++frame)
            sum += static_cast<double>(second[frame])
                * std::polar(1.0, -2 * std::numbers::pi * hertz * static_cast<double>(frame) / usualRate);
        return inDecibels(std::abs(sum));
    };
    const auto shaken = [&](float jitter) {
        return afterwards(sound, {.bits{allBits}, .jitter{jitter}, .tone{100}});
    };
    const Sound even = shaken(0), half = shaken(50), most = shaken(100);
    for (const int falseTone : {8000 - note, 8000 + note}) {
        CAPTURE(falseTone);
        CHECK(levelIn(half, falseTone) < levelIn(even, falseTone) - 2);
        CHECK(levelIn(most, falseTone) < levelIn(even, falseTone) - 10);
    }
    CHECK(std::abs(levelIn(most, note) - levelIn(even, note)) < 0.5);
    CHECK(std::abs(loudnessOf(most) - loudnessOf(even)) < 0.2);
}

TEST_CASE("with Rate at its highest, Jitter has nothing to shake at any sample rate")
{
    const Sound sound = tone(Wave::saw, 2, 480, -6, 20);
    for (const double rate : {44100.0, 48000.0, 96000.0}) {
        CAPTURE(rate);
        CHECK(afterwards(sound, {.rate{fullRate}, .jitter{100}}, all, rate)
            == afterwards(sound, {.rate{fullRate}}, all, rate));
    }
}

TEST_CASE("a slide of Bits and Rate in the crusher goes through the values that a person can choose")
{
    const Sound sound = tone(Wave::saw, 2, 480, -6, 20);
    CHECK(afterwards(sound, {.bits{3.4f, true}, .rate{3690, true}}) == afterwards(sound, {.bits{3}, .rate{3600}}));
    CHECK(afterwards(sound, {.bits{3.6f, true}, .rate{3710, true}}) == afterwards(sound, {.bits{4}, .rate{3800}}));
}

TEST_CASE("Bits says how many steps of loudness a sound has")
{
    const auto heightsAt = [](float bits, double decibels) {
        const Sound after =
            afterwards(tone(Wave::sine, 1, 480, decibels), {.bits{bits}, .rate{fullRate}, .tone{100}});
        return jumpsIn(std::span(after).last(4800));
    };
    for (const double decibels : {0.0, -20.0, -50.0}) { // At 1 bit, there is only up, down and nothing between.
        CAPTURE(decibels);
        const auto heights = heightsAt(1, decibels);
        CHECK(heights.size() == 40); // Four jumps in each of the ten waves.
        for (const double height : heights)
            CHECK(height == doctest::Approx(1).epsilon(0.15));
    }
    for (const auto [bits, jumps] : {std::pair{2.0f, 80.0}, {3.0f, 160.0}, {4.0f, 320.0}}) {
        CAPTURE(bits);
        CHECK(std::abs(static_cast<double>(heightsAt(bits, 0).size()) - jumps) < 3);
    }
    CHECK(heightsAt(4, -20).size() < 80); // A quiet sound is rougher.
}

TEST_CASE("a sound stays about as loud in the crusher, whatever Bits says and however quiet it is")
{
    for (const Wave wave : {Wave::sine, Wave::square, Wave::saw})
        for (const int times : {1, 4, 9}) // From 100 to 900 Hz.
            for (const double decibels : {-3.0, -20.0, -50.0}) {
                const Sound before = tone(wave, times, 480, decibels);
                for (const float bits : {1.0f, 2.0f, 4.0f, 8.0f})
                    for (const float rate : {8000.0f, fullRate}) {
                        CAPTURE(static_cast<int>(wave));
                        CAPTURE(times);
                        CAPTURE(decibels);
                        CAPTURE(bits);
                        const Sound after = afterwards(before, {.bits{bits}, .rate{rate}, .tone{100}});
                        CHECK(std::abs(loudnessOf(after) - loudnessOf(before)) < 4);
                    }
            }
}

TEST_CASE("a note that dies away ends in silence in the crusher, also at 1 bit")
{
    Sound sound = tone(Wave::saw, 2, 480, 0, 200);
    for (std::size_t frame = 0; frame < sound.size(); ++frame) // 60 dB in each second, and it never is quite silent.
        sound[frame] *= static_cast<float>(std::pow(10, -3.0 * static_cast<double>(frame) / 48000));
    for (const float bits : {1.0f, 4.0f}) {
        CAPTURE(bits);
        const Sound after = afterwards(sound, {.bits{bits}});
        const std::span<const float> whole(after);
        for (const std::size_t second : {0u, 1u}) { // It fades with the note, and does not stop before.
            const auto part = whole.subspan(48000 * second, 4800);
            const double before = loudnessOf(std::span<const float>(sound).subspan(48000 * second, 4800));
            CHECK(std::abs(loudnessOf(part) - before) < 4);
        }
        const std::size_t end = 48000 * 14 / 10; // The note is 84 dB down.
        CHECK(loudest(std::span<const float>(sound).subspan(end, 4800)) > 0.00001f);
        CHECK(loudest(whole.subspan(end, 4800)) < 0.000001f);
    }
}

TEST_CASE("a soft note right after a loud one is soon heard in the crusher, also at 1 bit")
{
    for (const auto [decibels, wait] : {std::pair{-32.0, std::size_t{720}}, {-42.0, std::size_t{960}}}) {
        const Sound soft = tone(Wave::sine, 2, 480, decibels, 20);
        Sound sound = tone(Wave::sine, 2, 480, -12, 10);
        const std::size_t begins = sound.size();
        sound.insert(sound.end(), soft.begin(), soft.end());
        for (const float bits : {1.0f, 2.0f, 4.0f}) {
            CAPTURE(decibels);
            CAPTURE(bits);
            const Sound after = afterwards(sound, {.bits{bits}, .rate{fullRate}, .tone{100}});
            const auto wave = [&](const Sound& from) { return std::span(from).subspan(begins + wait, 480); };
            CHECK(std::abs(loudnessOf(wave(after)) - loudnessOf(wave(sound))) < 4);
        }
    }
}

TEST_CASE("the part of a track that goes past the crusher comes out as late as the rest")
{
    const Sound sound = tone(Wave::sine, 60, 480, -6); // Four samples are half of its wave.
    const Sound after = afterwards(sound, {.bits{15}, .rate{fullRate}, .tone{100}}, 0.5f);
    CHECK(std::abs(loudnessOf(after) - loudnessOf(sound)) < 0.1);
}

TEST_CASE("with Clean bass, the crusher leaves what is below as it is, and makes the rest as rough as before")
{
    const auto crushed = [](const Sound& sound, float cleanBass) {
        return afterwards(sound, {.bits{1}, .rate{fullRate}, .tone{100}, .cleanBass{cleanBass}});
    };
    const Sound low = tone(Wave::sine, 1, 960, -6), high = tone(Wave::sine, 16, 480, -6); // 50 and 1600 Hz.
    CHECK(harmonicsOf(crushed(low, 0), 1, 960, 3)[2] > -25);
    const auto harmonics = harmonicsOf(crushed(low, 200), 1, 960, 40);
    CHECK(*std::max_element(harmonics.begin() + 1, harmonics.end()) < -45);
    CHECK(std::abs(loudnessOf(crushed(low, 200)) - loudnessOf(low)) < 0.1);
    CHECK(harmonicsOf(crushed(high, 200), 16, 480, 3)[2] > -25);
    CHECK(std::abs(loudnessOf(crushed(high, 200)) - loudnessOf(crushed(high, 0))) < 1);
}

TEST_CASE("Clean bass does not make a track quieter that only half goes through the crusher")
{
    const Sound sound = tone(Wave::sine, 5, 480, -6); // Where the split is, it turns the sound by half a wave.
    const Sound after =
        afterwards(sound, {.bits{15}, .rate{fullRate}, .tone{100}, .cleanBass{500}}, 0.5f);
    CHECK(std::abs(loudnessOf(after) - loudnessOf(sound)) < 0.1);
}

TEST_CASE("Tone and Volume of the crusher")
{
    const Sound sound = tone(Wave::sine, 2, 480, -6, 200);
    const auto highest = [&](float bright) {
        return harmonicsOf(afterwards(sound, {.bits{1}, .rate{fullRate}, .tone{bright}}), 2, 480, 51)[50];
    };
    CHECK(highest(0) < highest(70) - 10);
    CHECK(highest(70) < highest(100) - 2);
    const double usual = loudnessOf(afterwards(sound, Settings{}));
    CHECK(std::abs(loudnessOf(afterwards(sound, {.volume{24}})) - usual - 24) < 0.01);
    CHECK(std::abs(loudnessOf(afterwards(sound, {.volume{-12}})) - usual + 12) < 0.01);
}

TEST_CASE("no direct current comes out of the crusher")
{
    Sound sound(48000); // A thin pulse. Its long low side is less than one step.
    for (std::size_t frame = 0; frame < sound.size(); ++frame)
        sound[frame] = frame % 480 < 48 ? 0.9f * fullLevel : -0.1f * fullLevel;
    for (const float bits : {1.0f, 2.0f, 4.0f}) {
        CAPTURE(bits);
        const Sound after = afterwards(sound, {.bits{bits}});
        CHECK(inDecibels(std::abs(tonesOf(after, 480)[0]) / fullLevel) < -60);
    }
}

TEST_CASE("the two sides of a track are held at the same moments in the crusher")
{
    const Sound sound = tone(Wave::saw, 2, 480, -6, 20);
    const auto sidesWhenRightBeginsAt = [&](std::size_t frame) {
        CrusherEffect effect(usualRate);
        Tracks tracks(static_cast<int>(sound.size()));
        tracks.put(0, sound);
        std::ranges::fill(tracks.right(0).first(frame), 0.0f);
        run(effect, tracks, Settings{.bits{allBits}}, allTracks(all));
        return tracks;
    };
    Tracks later = sidesWhenRightBeginsAt(1007);
    for (std::size_t frame = 4800; frame < sound.size(); ++frame)
        if (std::abs(later.left(0)[frame] - later.right(0)[frame]) > 0.02f * fullLevel)
            FAIL("they differ at frame " << frame);

    // The side that is there already goes on as if nothing had begun.
    Tracks together = sidesWhenRightBeginsAt(0);
    CHECK(std::ranges::equal(later.left(0), together.left(0)));
}

TEST_CASE("a panned track keeps its balance in the crusher, also at 1 bit")
{
    const Sound left = tone(Wave::saw, 2, 480, 0, 20);
    const Sound right = tone(Wave::saw, 2, 480, -12, 20);
    for (const auto [bits, scale] : {std::pair{1.0f, 1.0f}, {4.0f, 0.0625f}}) {
        CAPTURE(bits);
        CAPTURE(scale);
        CrusherEffect effect(usualRate);
        Tracks tracks(static_cast<int>(left.size()));
        for (std::size_t frame = 0; frame < left.size(); ++frame) {
            tracks.left(0)[frame] = scale * left[frame];
            tracks.right(0)[frame] = scale * right[frame];
        }
        run(effect, tracks, {.bits{bits}, .rate{8000}, .tone{100}}, allTracks(all));
        const double balance = loudnessOf(tracks.right(0)) - loudnessOf(tracks.left(0));
        CHECK(std::abs(balance - (-12.0)) < 1.0);
    }
}

TEST_CASE("nothing comes out of the crusher in silence, and it is silent again soon after the last sound")
{
    CrusherEffect effect(usualRate);
    CHECK(effect.isSilent());
    Tracks nothing(480);
    int block = 0;
    const auto turnEverything = [&](int) {
        const float way = static_cast<float>(++block % 2);
        effect.follow(Settings{.bits{1 + 9 * way}, .rate{1000 + 39000 * way}, .tone{100 * way}, .volume{10 * way}},
            allTracks(all));
    };
    run(effect, nothing, turnEverything);
    CHECK(loudest(nothing.everything()) == 0.0f);
    CHECK(effect.isSilent());

    Tracks tracks(4800);
    tracks.fillWithNoise(1);
    run(effect, tracks, Settings{.bits{1}, .cleanBass{60}}, allTracks(all));
    CHECK_FALSE(effect.isSilent());
    double seconds = 0;
    while (!effect.isSilent() && seconds < 10) {
        nothing = Tracks(480);
        run(effect, nothing, turnEverything);
        seconds += 0.01;
    }
    CHECK(seconds < 0.3);
    CHECK(loudest(nothing.left(0)) < 0.00001f);
    run(effect, nothing = Tracks(480), turnEverything);
    CHECK(loudest(nothing.everything()) == 0.0f);
}

TEST_CASE("after a silence, a sound comes out as from a new crusher")
{
    Settings settings;
    SUBCASE("without Jitter") {}
    SUBCASE("with Jitter") { settings.jitter = {100}; }
    SUBCASE("with Clean bass") { settings.cleanBass = {60}; }
    const Sound sound = tone(Wave::saw, 3, 480, -3, 10);
    Sound twice = sound;
    twice.resize(sound.size() + 14437); // Not a whole number of held samples.
    twice.insert(twice.end(), sound.begin(), sound.end());
    const Sound after = afterwards(twice, settings);
    CHECK(std::ranges::equal(std::span(after).first(sound.size()), std::span(after).last(sound.size())));
}

TEST_CASE("nothing jumps when Tone, Volume or an amount of the crusher changes, or when it is put in or taken out")
{
    Settings usual{.bits{15}, .rate{45000}}; // Nearly as clean as the note, so a click would stand out.
    Settings changed = usual;
    float amountBefore = all;
    float amountAfterwards = all;
    float cornerOfSlide = 0.004f; // A straight slide of 20 ms has a small one where it begins and where it ends.
    SUBCASE("Tone up") { usual.tone = {0}, changed.tone = {100}; }
    SUBCASE("Tone down") { usual.tone = {100}, changed.tone = {0}; }
    SUBCASE("Volume")
    {
        changed.volume = {24};
        cornerOfSlide = 0.03f; // The sound is 16 times as loud where the slide ends.
    }
    SUBCASE("Clean bass") { changed.cleanBass = {100}; }
    SUBCASE("no Clean bass any more") { usual.cleanBass = {100}; }
    SUBCASE("more Clean bass") { usual.cleanBass = {60}, changed.cleanBass = {500}; }
    SUBCASE("put in") { amountBefore = 0; }
    SUBCASE("taken out") { amountAfterwards = 0; }
    SUBCASE("half of it") { amountAfterwards = 0.5f; }
    SUBCASE("nothing left to crush") { changed.bits = {allBits}, changed.rate = {fullRate}, usual.tone = {0}; }
    SUBCASE("something to crush again") { usual.bits = {allBits}, usual.rate = {fullRate}, changed.tone = {0}; }

    // The change comes at different moments of the wave.
    const Sound sound = tone(Wave::sine, 1, 480, -6, 40);
    for (const int when : {4800, 4920, 5040, 5160}) {
        CAPTURE(when);
        CrusherEffect effect(usualRate);
        Tracks tracks(static_cast<int>(sound.size()));
        tracks.put(0, sound);
        const auto follow = [&](int frame) {
            const bool isAfter = frame >= when;
            effect.follow(isAfter ? changed : usual, allTracks(isAfter ? amountAfterwards : amountBefore));
        };
        run(effect, tracks, follow, 120);
        const std::span<const float> after = tracks.left(0);
        const float usualCorner = std::max(sharpest(after.subspan(3000, 1000)), sharpest(after.last(4800)));
        const float cornerWithin = sharpest(after.subspan(4000, 4800));
        MESSAGE("values: corner ", cornerWithin / fullLevel, ", usually ", usualCorner / fullLevel);
        CHECK(cornerWithin < 1.5f * usualCorner + cornerOfSlide * fullLevel);
    }
}

TEST_CASE("when a track gets quieter, the crusher makes it as rough as before, and the track beside it does not change")
{
    constexpr float quieter = 0.25f; // A power of two, so that not even the last digit is another one.
    const Sound sound = tone(Wave::saw, 2, 480, -3, 20);
    const auto endsWith = [&](bool isQuieter) {
        CrusherEffect effect(usualRate);
        Tracks tracks(static_cast<int>(sound.size()));
        tracks.put(0, sound);
        tracks.put(1, sound);
        const int half = tracks.frames / 2;
        effect.follow(Settings{.cleanBass{200}}, allTracks(all));
        effect.letThrough(tracks.part(0, half));
        if (isQuieter) {
            std::array<float, trackCount> gains;
            gains.fill(1);
            gains[0] = quieter;
            effect.turnDown(gains);
            for (float& sample : tracks.left(0).last(static_cast<std::size_t>(half)))
                sample *= quieter;
        }
        effect.letThrough(tracks.part(half, half));
        const auto endOf = [&](std::size_t track) {
            const std::span<const float> end = tracks.left(track).last(static_cast<std::size_t>(half));
            return Sound(end.begin(), end.end());
        };
        return std::array{endOf(0), endOf(1)};
    };
    auto expected = endsWith(false);
    REQUIRE(loudest(expected[1]) > 0);
    for (float& sample : expected[0])
        sample *= quieter;
    CHECK(endsWith(true) == expected);

    CrusherEffect effect(usualRate);
    Tracks tracks(480);
    tracks.fillWithNoise(0.3f);
    effect.turnDown({});
    run(effect, tracks, Settings{}, allTracks(all));
    CHECK(loudest(tracks.everything()) == 0.0f);
}

TEST_CASE("a broken sample or setting leaves nothing behind in the crusher")
{
    constexpr float infinite = std::numeric_limits<float>::infinity();
    constexpr float notANumber = std::numeric_limits<float>::quiet_NaN();
    for (const float broken : {infinite, -infinite, notANumber, std::numeric_limits<float>::max()}) {
        CAPTURE(broken);
        CrusherEffect effect(usualRate);
        Tracks tracks(4800);
        tracks.fillWithNoise(0.3f);
        tracks.left(0)[1000] = broken;
        run(effect, tracks, Settings{.bits{1}}, allTracks(all));
        CHECK(loudest(tracks.left(0)) < 1); // It counts as silence.
        const Sound everything = tracks.everything();
        CHECK(std::ranges::all_of(everything, [](float sample) { return std::isfinite(sample); }));
    }
    const Sound sound = tone(Wave::saw, 2, 480, -6, 10);
    const auto isTheSame = [&](const Settings& wrong, const Settings& right) {
        return afterwards(sound, wrong) == afterwards(sound, right);
    };
    for (const float low : {-100.0f, -infinite, notANumber})
        CHECK(isTheSame(
            {.bits{low}, .rate{low}, .jitter{low}, .tone{low}, .volume{low}},
            {.bits{1}, .rate{1000}, .jitter{0}, .tone{0}, .volume{-12}}));
    for (const float high : {100'000.0f, infinite})
        CHECK(isTheSame({.bits{high}, .rate{high}, .tone{high}, .volume{high}},
            {.bits{allBits}, .rate{fullRate}, .tone{100}, .volume{24}}));
}

TEST_CASE("the loudest sounds stay within bounds in the crusher at every sample rate")
{
    for (const double rate : {8000.0, 22050.0, 44100.0, 96000.0, 192000.0}) {
        CAPTURE(rate);
        std::mt19937 dice(1);
        CrusherEffect effect(rate);
        Tracks tracks(static_cast<int>(rate / 2));
        tracks.fillWithNoise(1);
        const auto somewhere = [&](int) {
            const auto any = [&](int most) { return static_cast<float>(dice() % static_cast<unsigned>(most + 1)); };
            const Settings settings{
                .bits{1 + any(15)}, .rate{1000 + any(47000)}, .jitter{any(100)}, .tone{any(100)},
                .cleanBass{250 * any(2)}, .volume{any(36) - 12}};
            effect.follow(settings, allTracks(any(4) / 4));
        };
        run(effect, tracks, somewhere, static_cast<int>(rate / 100));
        CHECK(loudest(tracks.everything()) < 32); // With 24 dB more from Volume.
    }
}

TEST_CASE("blocks of any size give the same sound in the crusher, also while everything slides")
{
    const auto soundIn = [](const std::function<int()>& blockSize) {
        std::mt19937 dice(3);
        CrusherEffect effect(usualRate);
        Tracks tracks(48000);
        tracks.fillWithNoise(0.4f);
        for (int start = 6000; start + 18000 < tracks.frames; start += 20000) // Long enough to fall silent.
            for (const StereoBlock& block : tracks.blocks())
                block.part(start, 18000).clear();
        for (int done = 0; done < tracks.frames;) {
            const auto any = [&](int most) { return static_cast<float>(dice() % static_cast<unsigned>(most + 1)); };
            const bool slides = dice() % 2 == 0;
            const Settings settings{.bits{1 + any(15), slides},
                .rate{1000 + any(47000), slides},
                .jitter{any(100), slides},
                .tone{any(100), slides},
                .cleanBass{250 * any(2)},
                .volume{any(36) - 12, slides}};
            Amounts amounts{};
            for (HeardValue& amount : amounts)
                amount.now = dice() % 2 == 0 ? any(100) / 100 : 0.0f;
            const int next = std::min(tracks.frames, done + 1 + static_cast<int>(dice() % 3000));
            while (done < next) {
                const int frames = std::min(blockSize(), next - done);
                effect.follow(settings, amounts);
                effect.letThrough(tracks.part(done, frames));
                done += frames;
            }
        }
        return tracks.everything();
    };
    const Sound inLargeBlocks = soundIn([] { return 4096; });
    CHECK(inLargeBlocks == soundIn([] { return 1; }));
    CHECK(inLargeBlocks == soundIn([dice = std::mt19937(5)]() mutable { return 1 + static_cast<int>(dice() % 700); }));
}

TEST_CASE("the crusher takes no memory on the sound thread")
{
    CrusherEffect effect(usualRate);
    Tracks tracks(4800);
    tracks.fillWithNoise(0.3f);
    const TrackBlocks blocks = tracks.blocks();
    const std::size_t before = allocationsOnThisThread();
    effect.follow(Settings{}, allTracks(0.5f));
    effect.letThrough(blocks);
    effect.follow(Settings{.bits{1}, .rate{1500}, .tone{0}}, allTracks(all));
    effect.letThrough(blocks);
    effect.leave();
    effect.letThrough(blocks);
    CHECK(effect.isSilent());
    CHECK(allocationsOnThisThread() == before);
}
