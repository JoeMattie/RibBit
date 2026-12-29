#include "synth/mix/FuzzEffect.h"

#include "synth/mix/HardCorner.h"
#include "synth/mix/Headroom.h"
#include "synth/mix/TubeDriveEffect.h"
#include "synth/mix/tests/ThroughTracks.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <limits>
#include <random>
#include <span>
#include <string>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::throughtracks;

namespace {

/// A test names only the settings that it is about.
struct Settings {
    HeardValue drive{70};
    HeardValue fuzz{30};
    HeardValue tone{60};
    HeardValue volume{0};

    operator HeardFuzz() const { return {.drive = drive, .fuzz = fuzz, .tone = tone, .volume = volume}; }
};

void run(FuzzEffect& effect, Tracks& tracks, const Settings& settings, const Amounts& amounts)
{
    run(effect, tracks, [&](int) { effect.follow(settings, amounts); });
}

Sound afterwards(const Sound& sound, const std::function<void(FuzzEffect&, int)>& follow, double rate = usualRate)
{
    return soundThrough(sound, follow, rate);
}

Sound afterwards(const Sound& sound, const Settings& settings, float amount = all, double rate = usualRate)
{
    const auto follow = [&](FuzzEffect& effect, int) { effect.follow(settings, allTracks(amount)); };
    return afterwards(sound, follow, rate);
}

/// What comes out of a hard corner for one moment.
double cutOff(double value, double gapAbove, double gapBelow)
{
    return std::clamp(value - gapAbove, 0.0, 1.0) - std::clamp(-value - gapBelow, 0.0, 1.0);
}

/// How far two sounds are apart when they are made equally loud: the middle of the differences between the harmonics.
double distanceBetween(const std::vector<double>& one, const std::vector<double>& other)
{
    double sum = 0;
    double squares = 0;
    for (std::size_t number = 0; number < one.size(); ++number) {
        const double difference = std::max(one[number], -50.0) - std::max(other[number], -50.0);
        sum += difference;
        squares += difference * difference;
    }
    const auto count = static_cast<double>(one.size());
    return std::sqrt(std::max(0.0, squares / count - sum * sum / (count * count)));
}

} // namespace

TEST_CASE("the Fuzz hears its sliders as the song has them, and the volume in whole decibels")
{
    const Fuzz fuzz{.drive{10}, .fuzz{20}, .tone{30}, .volume{-7}, .isOn = false};
    CHECK(asHeard(fuzz) == HeardFuzz{.drive = {10}, .fuzz = {20}, .tone = {30}, .volume = {-3.5f}, .isOn = false});
    CHECK(asHeard(Fuzz{}) == HeardFuzz(Settings{}));
}

TEST_CASE("what comes out of the hard corner is the average between the last three moments")
{
    std::mt19937 dice(1);
    const auto any = [&](double most) { return most * (static_cast<double>(dice() % 20001) / 10000 - 1); };
    for (const double spread : {20.0, 2.0, 0.3, 0.01, 0.00001, 0.0})
        for (int round = 0; round < 40; ++round) {
            const double around = any(2.5);
            const double one = around + any(spread);
            const double two = around + any(spread);
            const double three = around + any(spread);
            const double gapAbove = round % 2 * std::abs(any(1.5));
            const double gapBelow = round % 2 * std::abs(any(1.5));
            // Each mix of the three counts as much as any other.
            constexpr int parts = 300;
            double sum = 0;
            for (int first = 0; first < parts; ++first)
                for (int second = 0; first + second < parts; ++second) {
                    const double a = (first + 1.0 / 3) / parts;
                    const double b = (second + 1.0 / 3) / parts;
                    sum += cutOff(a * one + b * two + (1 - a - b) * three, gapAbove, gapBelow);
                }
            const double expected = sum / (parts * (parts + 1) / 2.0);
            const float average = HardCorner::of(static_cast<float>(one), static_cast<float>(two),
                static_cast<float>(three), static_cast<float>(gapAbove), static_cast<float>(gapBelow));
            CAPTURE(spread);
            CAPTURE(around);
            CHECK(std::abs(average - expected) < 0.004);
        }
    CHECK(HardCorner::of(0, 0, 0, 0, 0) == 0.0f);
    CHECK(HardCorner::of(1000, 1000, -1000, 0, 0) == doctest::Approx(0.5).epsilon(0.01)); // From one end to the other.
}

TEST_CASE("a track that does not go through the Fuzz keeps its exact samples, and the others do not hear it")
{
    const Sound sound = tone(Wave::saw, 2, 480, -6, 20);
    const auto tracksWith = [&](float levelOfOthers) {
        FuzzEffect effect(usualRate);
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

TEST_CASE("with Drive at 0, the Fuzz leaves a sound as good as it was")
{
    for (const int hundreds : {1, 10, 50, 150}) {
        CAPTURE(hundreds);
        const Sound before = tone(Wave::sine, hundreds, 480, 0);
        for (const float amount : {all, 0.5f}) {
            const Sound after = afterwards(before, {.drive{0}, .fuzz{100}}, amount);
            CHECK(std::abs(loudnessOf(after) - loudnessOf(before)) < 0.05);
            const auto tones = tonesOf(after, 480);
            for (std::size_t number = 0; number < tones.size(); ++number)
                if (number != static_cast<std::size_t>(hundreds) && std::abs(tones[number]) > 0.00001 * fullLevel)
                    FAIL_CHECK("a tone at " << number << " hundred hertz");
        }
    }
}

TEST_CASE("the Fuzz sounds clearly different from a Tube drive, however that one is set")
{
    for (const Wave wave : {Wave::saw, Wave::square})
        for (const int times : {1, 3}) {
            const Sound sound = tone(wave, times, 480, -6, 60);
            const auto harmonics = [&](const Sound& after) { return harmonicsOf(after, times, 480, 20); };
            std::vector<std::vector<double>> tubes;
            for (const float drive : {20.0f, 40.0f, 60.0f, 80.0f, 100.0f})
                for (const float bright : {0.0f, 50.0f, 100.0f})
                    tubes.push_back(harmonics(soundThrough<TubeDriveEffect>(sound, [&](TubeDriveEffect& effect, int) {
                        effect.follow({.drive = {drive}, .tone = {bright}, .volume = {0}}, allTracks(all));
                    })));
            for (const float fuzz : {0.0f, 100.0f}) {
                const auto own = harmonics(afterwards(sound, {.drive{100}, .fuzz{fuzz}}));
                double nearest = 100;
                for (const auto& tube : tubes)
                    nearest = std::min(nearest, distanceBetween(own, tube));
                MESSAGE("values: wave ", static_cast<int>(wave), " at ", 100 * times, " Hz, Fuzz ", fuzz, ": ", nearest,
                    " dB to the nearest");
                CHECK(nearest > 3);
            }
        }
}

TEST_CASE("Drive makes a sine buzz, and Fuzz tears it on one side")
{
    const auto harmonicsAt = [](float drive, float fuzz) {
        return harmonicsOf(afterwards(tone(Wave::sine, 2, 480, -6, 200), {.drive{drive}, .fuzz{fuzz}}), 2, 480, 21);
    };
    for (const float drive : {20.0f, 50.0f, 100.0f})
        for (const float fuzz : {0.0f, 50.0f, 100.0f}) {
            const auto levels = harmonicsAt(drive, fuzz);
            std::string text;
            for (const double level : levels)
                text += std::to_string(std::lround(level)) + " ";
            MESSAGE("values: Drive ", drive, ", Fuzz ", fuzz, ": ", text);
        }
    const auto hard = harmonicsAt(100, 0);
    CHECK(hard[14] > -25);
    CHECK(hard[14] > harmonicsAt(20, 0)[14] + 40);
    CHECK(hard[1] < -70); // Only every other harmonic comes from a cut that is the same on both sides.
    CHECK(harmonicsAt(100, 100)[1] > -30);
}

TEST_CASE("high notes bring up next to no false tones in the Fuzz, also with all Drive")
{
    double rate = 0;
    double more = 0; // At a high rate, the corners work at two times that and no longer at four times.
    SUBCASE("44.1 kHz") { rate = 44100; }
    SUBCASE("48 kHz") { rate = 48000; }
    SUBCASE("96 kHz") { rate = 96000, more = 15; }
    const int stretch = static_cast<int>(rate / 100);
    const auto worst = [&](int hundreds, float fuzz) {
        double most = -200;
        for (const Wave wave : {Wave::sine, Wave::square, Wave::saw})
            most = std::max(most,
                falseTones(afterwards(tone(wave, hundreds, stretch, -6),
                               {.drive{100}, .fuzz{fuzz}, .tone{100}}, all, rate),
                    hundreds, stretch, rate));
        MESSAGE("values: ", rate, " Hz, Fuzz ", fuzz, ", a note of ", 100 * hundreds, " Hz: ", most, " dB");
        return most;
    };
    for (const float fuzz : {0.0f, 100.0f}) {
        CHECK(worst(11, fuzz) < -68 + more); // At 44.1 kHz, 100 Hz beside the note.
        CHECK(worst(23, fuzz) < -75 + more);
        CHECK(worst(41, fuzz) < -68 + more);
        CHECK(worst(83, fuzz) < -62 + more); // The highest note.
    }
}

TEST_CASE("a sound stays about as loud in the Fuzz, whatever the sliders say")
{
    for (const Wave wave : {Wave::sine, Wave::square, Wave::saw})
        for (const int times : {1, 2, 4, 9}) // From 100 to 900 Hz.
            for (const float decibels : {-8.0f, -30.0f}) {
                const Sound before = tone(wave, times, 480, decibels);
                for (const float drive : {25.0f, 50.0f, 100.0f})
                    for (const float fuzz : {0.0f, 100.0f}) {
                        CAPTURE(static_cast<int>(wave));
                        CAPTURE(times);
                        CAPTURE(decibels);
                        CAPTURE(drive);
                        CAPTURE(fuzz);
                        const Sound after = afterwards(before, {.drive{drive}, .fuzz{fuzz}});
                        CHECK(std::abs(loudnessOf(after) - loudnessOf(before)) < 4); // The highs count more there.
                    }
            }
}

TEST_CASE("a quieter note right after a loud one soon has its own loudness in the Fuzz")
{
    Sound sound = tone(Wave::saw, 2, 480, -12, 50);
    const std::size_t startOfQuiet = sound.size();
    const Sound quiet = tone(Wave::saw, 2, 480, -22, 50);
    sound.insert(sound.end(), quiet.begin(), quiet.end());
    for (const float drive : {40.0f, 70.0f, 100.0f}) {
        CAPTURE(drive);
        const Sound after = afterwards(sound, {.drive{drive}});
        const std::span<const float> note = std::span(after).subspan(startOfQuiet);
        const double fromFortyToSixty = loudnessOf(note.subspan(960, 1920)); // The last half of it counts.
        CHECK(std::abs(fromFortyToSixty - loudnessOf(note)) < 2);
    }
}

TEST_CASE("the Fuzz brings up no noise after a note")
{
    Sound sound = tone(Wave::saw, 1, 480, -6);
    const Sound noise = [] {
        Tracks tracks(48000);
        tracks.fillWithNoise(0.0003f * fullLevel);
        return Sound(tracks.left(0).begin(), tracks.left(0).end());
    }();
    sound.insert(sound.end(), noise.begin(), noise.end());
    for (const float fuzz : {0.0f, 100.0f}) {
        const Sound after = afterwards(sound, {.drive{100}, .fuzz{fuzz}});
        CHECK(loudnessOf(std::span(after).last(24000)) < loudnessOf(std::span(noise).last(24000)) + 3);
    }
}

TEST_CASE("Tone and Volume of the Fuzz")
{
    const Sound sound = tone(Wave::sine, 2, 480, -6, 200);
    const auto highest = [&](float bright) {
        return harmonicsOf(afterwards(sound, {.drive{100}, .fuzz{0}, .tone{bright}}), 2, 480, 21)[20];
    };
    CHECK(highest(0) < highest(50) - 6);
    CHECK(highest(50) < highest(100) - 2);
    const double usual = loudnessOf(afterwards(sound, Settings{}));
    CHECK(std::abs(loudnessOf(afterwards(sound, {.volume{24}})) - usual - 24) < 0.01);
    CHECK(std::abs(loudnessOf(afterwards(sound, {.volume{-12}})) - usual + 12) < 0.01);
}

TEST_CASE("no direct current comes out of the Fuzz")
{
    for (const Wave wave : {Wave::sine, Wave::square, Wave::saw})
        for (const float fuzz : {0.0f, 100.0f}) {
            const Sound after = afterwards(tone(wave, 1, 480, 0, 200), {.drive{100}, .fuzz{fuzz}});
            CHECK(inDecibels(std::abs(tonesOf(after, 480)[0]) / fullLevel) < -80);
        }
}

TEST_CASE("nothing comes out of the Fuzz in silence, and it is silent again soon after the last sound")
{
    FuzzEffect effect(usualRate);
    CHECK(effect.isSilent());
    Tracks nothing(480);
    int block = 0;
    const auto turnEverything = [&](int) {
        const float value = static_cast<float>(++block % 2 * 100);
        effect.follow(Settings{.drive{value}, .fuzz{value}, .tone{value}, .volume{value / 10}}, allTracks(all));
    };
    run(effect, nothing, turnEverything);
    CHECK(loudest(nothing.everything()) == 0.0f);
    CHECK(effect.isSilent());

    Tracks tracks(4800);
    tracks.fillWithNoise(1);
    run(effect, tracks, Settings{.drive{100}}, allTracks(all));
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

TEST_CASE("after a silence, a sound comes out as from a new Fuzz")
{
    const Sound sound = tone(Wave::saw, 3, 480, -3, 10);
    Sound twice = sound;
    twice.resize(sound.size() + 14400);
    twice.insert(twice.end(), sound.begin(), sound.end());
    const Sound after = afterwards(twice, {.drive{90}, .fuzz{80}});
    CHECK(std::ranges::equal(std::span(after).first(sound.size()), std::span(after).last(sound.size())));
}

TEST_CASE("nothing jumps when a setting of the Fuzz changes, or when it is put in or taken out")
{
    Settings usual;
    Settings changed;
    float amountBefore = all;
    float amountAfterwards = all;
    float mostSharper = 1.5f;
    float cornerOfSlide = 0.004f; // A straight slide of 20 ms has a small one where it begins and where it ends.
    SUBCASE("Drive up") { usual.drive = {0}, changed.drive = {100}; }
    SUBCASE("Drive down") { usual.drive = {100}, changed.drive = {0}; }
    SUBCASE("Fuzz up") { usual.fuzz = {0}, changed.fuzz = {100}; }
    SUBCASE("Fuzz down") { usual.fuzz = {100}, changed.fuzz = {0}; }
    SUBCASE("Tone up") { usual.tone = {0}, changed.tone = {100}; }
    SUBCASE("Tone down") { usual.tone = {100}, changed.tone = {0}; }
    SUBCASE("Volume") { changed.volume = {24}; }
    SUBCASE("everything")
    {
        usual = {.drive{10}, .fuzz{100}, .tone{0}, .volume{-12}};
        changed = {.drive{90}, .fuzz{0}, .tone{100}, .volume{24}};
        mostSharper = 1.9f; // Too loud for a moment, until it has measured how loud the new sound is.
    }
    SUBCASE("put in") { amountBefore = 0; }
    SUBCASE("taken out") { amountAfterwards = 0; }

    // The change comes at different moments of the wave.
    const Sound sound = tone(Wave::sine, 1, 480, -6, 40);
    for (const int when : {4800, 4920, 5040, 5160}) {
        CAPTURE(when);
        FuzzEffect effect(usualRate);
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
        CHECK(cornerWithin < mostSharper * usualCorner + cornerOfSlide * fullLevel);
    }
}

TEST_CASE("a broken sample or setting leaves nothing behind in the Fuzz")
{
    constexpr float infinite = std::numeric_limits<float>::infinity();
    constexpr float notANumber = std::numeric_limits<float>::quiet_NaN();
    for (const float broken : {infinite, -infinite, notANumber, std::numeric_limits<float>::max(), 9e11f}) {
        CAPTURE(broken);
        FuzzEffect effect(usualRate);
        Tracks tracks(4800);
        tracks.fillWithNoise(0.3f);
        tracks.left(0)[1000] = broken;
        run(effect, tracks, Settings{.drive{100}, .fuzz{100}}, allTracks(all));
        const Sound everything = tracks.everything();
        CHECK(std::ranges::all_of(everything, [](float sample) { return std::isfinite(sample); }));
        CHECK(loudest(tracks.left(1)) < 4);
    }
    const Sound sound = tone(Wave::saw, 2, 480, -6, 10);
    const auto isTheSame = [&](const Settings& wrong, const Settings& right) {
        return afterwards(sound, wrong) == afterwards(sound, right);
    };
    for (const float low : {-100.0f, -infinite, notANumber})
        CHECK(isTheSame({.drive{low}, .fuzz{low}, .tone{low}, .volume{low}},
            {.drive{0}, .fuzz{0}, .tone{0}, .volume{-12}}));
    for (const float high : {500.0f, infinite})
        CHECK(isTheSame({.drive{high}, .fuzz{high}, .tone{high}, .volume{high}},
            {.drive{100}, .fuzz{100}, .tone{100}, .volume{24}}));
}

TEST_CASE("the loudest sounds stay within bounds in the Fuzz at every sample rate")
{
    for (const double rate : {8000.0, 22050.0, 44100.0, 96000.0, 192000.0}) {
        CAPTURE(rate);
        std::mt19937 dice(1);
        FuzzEffect effect(rate);
        Tracks tracks(static_cast<int>(rate / 2));
        tracks.fillWithNoise(1);
        const auto somewhere = [&](int) {
            const auto any = [&](int most) { return static_cast<float>(dice() % static_cast<unsigned>(most + 1)); };
            const Settings settings{.drive{any(100)}, .fuzz{any(100)}, .tone{any(100)}, .volume{any(36) - 12}};
            effect.follow(settings, allTracks(any(4) / 4));
        };
        run(effect, tracks, somewhere, static_cast<int>(rate / 100));
        CHECK(loudest(tracks.everything()) < 32); // With 24 dB more from Volume.
    }
}

TEST_CASE("blocks of any size give the same sound in the Fuzz, also while everything slides")
{
    const auto soundIn = [](const std::function<int()>& blockSize) {
        std::mt19937 dice(3);
        FuzzEffect effect(usualRate);
        Tracks tracks(48000);
        tracks.fillWithNoise(0.4f);
        for (int start = 6000; start + 18000 < tracks.frames; start += 20000) // Long enough to fall silent.
            for (const StereoBlock& block : tracks.blocks())
                block.part(start, 18000).clear();
        for (int done = 0; done < tracks.frames;) {
            const auto any = [&](int most) { return static_cast<float>(dice() % static_cast<unsigned>(most + 1)); };
            const bool slides = dice() % 2 == 0;
            const Settings settings{.drive{any(100), slides}, .fuzz{any(100), slides}, .tone{any(100), slides},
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

TEST_CASE("when a track gets quieter, the Fuzz tears it as before, and the track beside it does not change")
{
    constexpr float quieter = 0.25f; // A power of two, so that not even the last digit is another one.
    const Sound sound = tone(Wave::saw, 2, 480, -3, 20);
    const auto soundWith = [&](bool isQuieter) {
        FuzzEffect effect(usualRate);
        Tracks tracks(static_cast<int>(sound.size()));
        tracks.put(0, sound);
        tracks.put(1, sound);
        const int half = tracks.frames / 2;
        effect.follow(Settings{.drive{90}, .fuzz{60}}, allTracks(all));
        effect.letThrough(tracks.part(0, half));
        if (isQuieter) {
            std::array<float, trackCount> gains;
            gains.fill(1);
            gains[0] = quieter;
            effect.turnDown(gains);
            const StereoBlock second = tracks.part(half, half)[0];
            for (const std::span<float> side : {second.left, second.right})
                for (float& sample : side)
                    sample *= quieter;
        }
        effect.letThrough(tracks.part(half, half));
        const auto endOf = [&](std::size_t track) {
            const std::span<const float> end = tracks.left(track).last(static_cast<std::size_t>(half));
            return Sound(end.begin(), end.end());
        };
        return std::array{endOf(0), endOf(1)};
    };
    auto expected = soundWith(false);
    REQUIRE(loudest(expected[1]) > 0);
    for (float& sample : expected[0])
        sample *= quieter;
    CHECK(soundWith(true) == expected);

    FuzzEffect effect(usualRate);
    Tracks tracks(480);
    tracks.fillWithNoise(0.3f);
    effect.turnDown({});
    run(effect, tracks, Settings{}, allTracks(all));
    CHECK(loudest(tracks.everything()) == 0.0f);
}

TEST_CASE("the Fuzz takes no memory on the sound thread")
{
    FuzzEffect effect(usualRate);
    Tracks tracks(4800);
    tracks.fillWithNoise(0.3f);
    const TrackBlocks blocks = tracks.blocks();
    const std::size_t before = allocationsOnThisThread();
    effect.follow(Settings{}, allTracks(0.5f));
    effect.letThrough(blocks);
    effect.follow(Settings{.drive{100}, .fuzz{100}, .tone{0}}, allTracks(all));
    effect.letThrough(blocks);
    effect.turnDown({0.5f});
    effect.leave();
    effect.letThrough(blocks);
    CHECK(effect.isSilent());
    CHECK(allocationsOnThisThread() == before);
}
