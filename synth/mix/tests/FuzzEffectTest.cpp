#include "synth/mix/FuzzEffect.h"

#include "synth/mix/AmpEffect.h"
#include "synth/mix/Headroom.h"
#include "synth/mix/TubeDriveEffect.h"
#include "synth/mix/tests/ThroughTracks.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <numbers>
#include <random>
#include <span>
#include <string>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::throughtracks;

namespace {

/// A test names only the settings that it is about.
struct Settings {
    HeardValue drive{60};
    HeardValue fuzz{0};
    HeardValue tone{50};
    HeardValue volume{0};
    HeardValue octave{0};
    HeardValue starve{0};

    operator HeardFuzz() const
    {
        return {.drive = drive, .fuzz = fuzz, .tone = tone, .volume = volume, .octave = octave, .starve = starve};
    }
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
    const Fuzz fuzz{.drive{10},
        .fuzz{20},
        .tone{30},
        .volume{-7},
        .isOn = false,
        .octave{80},
        .starve{75}};
    CHECK(asHeard(fuzz)
        == HeardFuzz{.drive = {10},
            .fuzz = {20},
            .tone = {30},
            .volume = {-3.5f},
            .isOn = false,
            .octave = {80},
            .starve = {75}});
    CHECK(asHeard(Fuzz{}) == HeardFuzz(Settings{}));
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
            for (const float drive : {60.0f, 100.0f}) {
                const auto own = harmonics(afterwards(sound, {.drive{drive}}));
                double nearest = 100;
                for (const auto& tube : tubes)
                    nearest = std::min(nearest, distanceBetween(own, tube));
                MESSAGE("values: wave ", static_cast<int>(wave), " at ", 100 * times, " Hz, Drive ", drive, ": ",
                    nearest, " dB to the nearest");
                CHECK(nearest > 2.5);
            }
        }
}

TEST_CASE("a note that dies away sings on in the Fuzz, the longer the more Drive it has, and in no Tube drive or Amp")
{
    Sound note = tone(Wave::saw, 2, 480, -8);
    for (std::size_t frame = 0; frame < note.size(); ++frame) // 30 dB in a second.
        note[frame] *= static_cast<float>(std::pow(10, -1.5 * static_cast<double>(frame) / usualRate));
    const auto lostIn = [](const Sound& sound) { // So much quieter it gets in 0.4 seconds.
        const auto loudnessAt = [&](std::size_t frame) { return loudnessOf(std::span(sound).subspan(frame, 4800)); };
        return loudnessAt(0) - loudnessAt(19200);
    };
    REQUIRE(lostIn(note) == doctest::Approx(12).epsilon(0.01));
    const double withSome = lostIn(afterwards(note, {.drive{40}}));
    const double withUsual = lostIn(afterwards(note, {.drive{60}}));
    const double withAll = lostIn(afterwards(note, {.drive{100}}));
    MESSAGE("values: lost in 0.4 s with Drive 40, 60 and 100: ", withSome, ", ", withUsual, ", ", withAll, " dB");
    CHECK(withSome < 5.5);
    CHECK(withUsual < withSome - 0.8);
    CHECK(withAll < withUsual - 1);
    for (const float value : {30.0f, 60.0f, 100.0f}) {
        const double inTube = lostIn(soundThrough<TubeDriveEffect>(note, [&](TubeDriveEffect& effect, int) {
            effect.follow({.drive = {value}, .tone = {50}, .volume = {0}}, allTracks(all));
        }));
        const double inAmp = lostIn(soundThrough<AmpEffect>(note, [&](AmpEffect& effect, int) {
            effect.follow({.gain = {value}, .bass = {50}, .mid = {50}, .treble = {50}, .volume = {0}}, allTracks(all));
        }));
        MESSAGE("values: at ", value, "%, a Tube drive ", inTube, " and an Amp ", inAmp, " dB");
        CHECK(inTube > withUsual + 3);
        CHECK(inAmp > withUsual + 2.5);
    }
}

TEST_CASE("a bass keeps all of its low end in the Fuzz")
{
    constexpr int stretch = 960; // 50 Hz goes through it once.
    const auto lowShareOf = [&](const Sound& sound) { // Up to 200 Hz, in decibels.
        const auto tones = tonesOf(sound, stretch);
        double low = 0;
        double whole = 0;
        for (std::size_t number = 1; number < tones.size(); ++number) {
            whole += std::norm(tones[number]);
            low += number <= 4 ? std::norm(tones[number]) : 0;
        }
        return 10 * std::log10(low / whole);
    };
    for (const Wave wave : {Wave::saw, Wave::square}) {
        const Sound before = tone(wave, 1, stretch, -8);
        const double share = lowShareOf(afterwards(before, Settings{}));
        MESSAGE("values: wave ", static_cast<int>(wave), ": ", lowShareOf(before), " dB, and then ", share, " dB");
        CHECK(share > lowShareOf(before));
    }
}

TEST_CASE("the Fuzz makes a sine thick with soft highs, and tears it on one side when Fuzz goes up")
{
    const auto harmonicsAt = [](float drive, float fuzz) {
        return harmonicsOf(afterwards(tone(Wave::sine, 2, 480, -6, 200), {.drive{drive}, .fuzz{fuzz}}), 2, 480, 21);
    };
    for (const float drive : {20.0f, 60.0f, 100.0f})
        for (const float fuzz : {0.0f, 50.0f, 100.0f}) {
            const auto levels = harmonicsAt(drive, fuzz);
            std::string text;
            for (const double level : levels)
                text += std::to_string(std::lround(level)) + " ";
            MESSAGE("values: Drive ", drive, ", Fuzz ", fuzz, ": ", text);
        }
    const auto smooth = harmonicsAt(100, 0);
    CHECK(smooth[2] > -20);
    CHECK(smooth[14] < smooth[2] - 3); // At 3 kHz.
    CHECK(smooth[20] < smooth[2] - 7);
    CHECK(smooth[2] > harmonicsAt(20, 0)[2] + 5);
    CHECK(smooth[1] < -70); // Only every other harmonic comes from a bend that is the same on both sides.
    CHECK(harmonicsAt(100, 50)[1] > -35);
    CHECK(harmonicsAt(100, 100)[1] > -30);
}

TEST_CASE("high notes bring up next to no false tones in the Fuzz, also with all Drive")
{
    double rate = 0;
    double more = 0; // At a high rate, the stages work at two times that and no longer at four times.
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
    CHECK(worst(11, 0) < -80 + more);
    CHECK(worst(23, 0) < -80 + more);
    CHECK(worst(41, 0) < -75 + more);
    CHECK(worst(83, 0) < -60 + more); // The highest note.
    CHECK(worst(11, 100) < -75 + more);
    CHECK(worst(23, 100) < -72 + more);
    CHECK(worst(41, 100) < -57 + more);
    CHECK(worst(83, 100) < -45 + more);
}

TEST_CASE("a usual sound stays about as loud in the Fuzz, whatever the sliders say")
{
    for (const Wave wave : {Wave::sine, Wave::square, Wave::saw})
        for (const int times : {1, 2, 4, 9}) { // From 100 to 900 Hz.
            const Sound before = tone(wave, times, 480, -11);
            for (const float drive : {25.0f, 50.0f, 100.0f})
                for (const float fuzz : {0.0f, 100.0f})
                    for (const float bright : {0.0f, 50.0f, 100.0f}) {
                        CAPTURE(static_cast<int>(wave));
                        CAPTURE(times);
                        CAPTURE(drive);
                        CAPTURE(fuzz);
                        CAPTURE(bright);
                        const Sound after = afterwards(before, {.drive{drive}, .fuzz{fuzz}, .tone{bright}});
                        CHECK(std::abs(loudnessOf(after) - loudnessOf(before)) < 4); // The highs count more there.
                    }
        }
}

TEST_CASE("the Fuzz lifts a quiet track and holds back a loud one, and a fader still makes its track quieter")
{
    for (const Wave wave : {Wave::sine, Wave::square, Wave::saw})
        for (const float drive : {60.0f, 100.0f}) {
            CAPTURE(static_cast<int>(wave));
            CAPTURE(drive);
            const auto loudnessAt = [&](double decibels) {
                return loudnessOf(afterwards(tone(wave, 2, 480, decibels), {.drive{drive}}))
                    - loudnessOf(tone(wave, 2, 480, 0));
            };
            const double loud = loudnessAt(-2); // As with the fader at 100%, at 60% and at 30%.
            const double usual = loudnessAt(-11);
            const double quiet = loudnessAt(-23);
            MESSAGE("values: Drive ", drive, ": ", loud, ", ", usual, ", ", quiet, " dB");
            CHECK(loud > -8);
            CHECK(loud < -4);
            CHECK(loud > usual + 0.5);
            CHECK(usual > quiet + 1);
            CHECK(quiet > -16);
        }
}

/// How far the loudest moment in the first 20 ms from `start` stands above the end of the note, in decibels.
double joltAt(std::size_t start, const Sound& sound)
{
    return inDecibels(loudest(std::span(sound).subspan(start, 960))) - inDecibels(loudest(std::span(sound).last(4800)));
}

TEST_CASE("after a silence, a note begins neither with a jolt nor too softly in the Fuzz")
{
    for (const Wave wave : {Wave::sine, Wave::square, Wave::saw})
        for (const int times : {1, 2, 9})
            for (const float drive : {60.0f, 100.0f}) {
                CAPTURE(static_cast<int>(wave));
                CAPTURE(times);
                CAPTURE(drive);
                Sound sound(4800);
                const Sound note = tone(wave, times, 480, -11, 30);
                sound.insert(sound.end(), note.begin(), note.end());
                const Sound after = afterwards(sound, {.drive{drive}});
                CHECK(joltAt(4800, after) < 2);
                const double atFirst = loudnessOf(std::span(after).subspan(4560, 480)); // The last half counts, 5 ms.
                CHECK(atFirst > loudnessOf(std::span(after).last(4800)) - 1.7);
            }
}

TEST_CASE("after a short rest, a note does not begin with a jolt in the Fuzz")
{
    for (const Wave wave : {Wave::sine, Wave::square, Wave::saw})
        for (const std::size_t rest : {2400u, 3600u, 4800u}) // From 50 to 100 ms.
            for (const float drive : {60.0f, 100.0f}) {
                CAPTURE(static_cast<int>(wave));
                CAPTURE(rest);
                CAPTURE(drive);
                const Sound note = tone(wave, 2, 480, -11, 30);
                Sound sound = note;
                sound.resize(note.size() + rest);
                sound.insert(sound.end(), note.begin(), note.end());
                CHECK(joltAt(note.size() + rest, afterwards(sound, {.drive{drive}})) < 3.5);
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

TEST_CASE("Tone goes from dark to bright in the Fuzz, and halfway the tones in the middle are quieter")
{
    const Sound sound = tone(Wave::saw, 1, 480, -62); // So quiet that nothing bends.
    const auto before = tonesOf(sound, 480);
    struct Heard {
        double low; ///< At 100 Hz, in decibels. Then at 600 Hz and at 2 kHz.
        double middle;
        double high;
    };
    const auto heardAt = [&](float bright) {
        const auto after = tonesOf(afterwards(sound, {.drive{40}, .tone{bright}}), 480);
        const auto at = [&](std::size_t hundreds) {
            return inDecibels(std::abs(after[hundreds]) / std::abs(before[hundreds]));
        };
        return Heard{at(1), at(6), at(20)};
    };
    const Heard dark = heardAt(0);
    CHECK(dark.low > dark.middle + 4);
    CHECK(dark.middle > dark.high + 10);
    const Heard halfway = heardAt(50);
    MESSAGE("values: halfway ", halfway.low, ", ", halfway.middle, " and ", halfway.high, " dB");
    CHECK(halfway.low > halfway.middle + 6);
    CHECK(halfway.high > halfway.middle + 5);
    const Heard bright = heardAt(100);
    CHECK(bright.middle > bright.low + 2);
    CHECK(bright.high > bright.middle + 3);
}

TEST_CASE("Volume makes what comes out of the Fuzz louder and quieter")
{
    const Sound sound = tone(Wave::sine, 2, 480, -6, 200);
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
    SUBCASE("Octave up") { usual.octave = {0}, changed.octave = {100}; }
    SUBCASE("Octave down") { usual.octave = {100}, changed.octave = {0}; }
    SUBCASE("Starve up") { usual.starve = {0}, changed.starve = {100}; }
    SUBCASE("Starve down") { usual.starve = {100}, changed.starve = {0}; }
    SUBCASE("Octave and Starve")
    {
        usual = {.drive{70}, .octave{0}, .starve{0}};
        changed = {.drive{70}, .octave{80}, .starve{75}};
    }
    SUBCASE("everything")
    {
        usual = {.drive{10}, .fuzz{100}, .tone{0}, .volume{-12}, .octave{100}, .starve{0}};
        changed = {.drive{90}, .fuzz{0}, .tone{100}, .volume{24}, .octave{0}, .starve{100}};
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
        run(effect, tracks, Settings{.drive{100}, .fuzz{100}, .octave{80}, .starve{75}}, allTracks(all));
        const Sound everything = tracks.everything();
        CHECK(std::ranges::all_of(everything, [](float sample) { return std::isfinite(sample); }));
        CHECK(loudest(tracks.left(1)) < 4);
    }
    const Sound sound = tone(Wave::saw, 2, 480, -6, 10);
    const auto isTheSame = [&](const Settings& wrong, const Settings& right) {
        return afterwards(sound, wrong) == afterwards(sound, right);
    };
    for (const float low : {-100.0f, -infinite, notANumber})
        CHECK(isTheSame({.drive{low}, .fuzz{low}, .tone{low}, .volume{low}, .octave{low}, .starve{low}},
            {.drive{0}, .fuzz{0}, .tone{0}, .volume{-12}, .octave{0}, .starve{0}}));
    for (const float high : {500.0f, infinite})
        CHECK(isTheSame({.drive{high}, .fuzz{high}, .tone{high}, .volume{high}, .octave{high}, .starve{high}},
            {.drive{100}, .fuzz{100}, .tone{100}, .volume{24}, .octave{100}, .starve{100}}));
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
            const Settings settings{.drive{any(100)}, .fuzz{any(100)}, .tone{any(100)}, .volume{any(36) - 12},
                .octave{any(100)}, .starve{any(100)}};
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
                .volume{any(36) - 12, slides}, .octave{dice() % 3 == 0 ? 0.0f : any(100), slides},
                .starve{dice() % 3 == 0 ? 0.0f : any(100), slides}};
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
    effect.follow(Settings{.drive{100}, .fuzz{100}, .tone{0}, .octave{80}, .starve{75}}, allTracks(all));
    effect.letThrough(blocks);
    effect.turnDown({0.5f});
    effect.leave();
    effect.letThrough(blocks);
    CHECK(effect.isSilent());
    CHECK(allocationsOnThisThread() == before);
}

namespace {

/// Deterministic integer-derived noise in [-1, 1], independent of libm float rounding.
float integerNoise(std::uint64_t state)
{
    state += 0x9E3779B97F4A7C15ULL;
    state = (state ^ (state >> 30)) * 0xBF58476D1CE4E5B9ULL;
    state = (state ^ (state >> 27)) * 0x94D049BB133111EBULL;
    state ^= (state >> 31);
    const std::int32_t signedSample = static_cast<std::int32_t>(state >> 40) - (1 << 23);
    return static_cast<float>(signedSample) / static_cast<float>(1 << 23);
}

/// Exact pre-Octave/Starve Fuzzes implementation compiled with the same toolchain and flags.
struct ReferenceFuzzKnobs {
    float clean = 1;
    float dirty = 0;
    float firstGain = 1;
    float softBelow = 1;
    float gapAbove = 0;
    float gapBelow = 0;
    float thinnedStep = 1;
    float thinning = 0;
    float dark = 1;
    float bright = 0;
};

struct ReferenceFuzzRates {
    static constexpr double thinnedBelow = 100;
    static constexpr double tornThinnedBelow = 500;
    static constexpr double softenedAbove = 5000;
    static constexpr double firstRoundedAbove = 2000;
    static constexpr double secondRoundedAbove = 2500;
    static constexpr double darkBelow = 280;
    static constexpr double brightAbove = 2200;
    static constexpr double letOutAbove = 10;
    static constexpr double heardMoreAbove = 1700;
    static constexpr float thinning = 0.4f;
    static constexpr float tornThinning = 0.9f;
    static constexpr float leastGain = 2;
    static constexpr float mostGain = 30;
    static constexpr float tornGain = 10;
    static constexpr float darkInBright = 0.5f;
    static constexpr float mostBright = 3;
    static constexpr float widestAbove = 0.85f;
    static constexpr float widestBelow = 0.5f;
    static constexpr double secondsToGetLouder = 0.002;
    static constexpr double secondsToGetQuieter = 0.12;
    static constexpr double secondsOfLoudness = 0.015;
    static constexpr double restSeconds = 0.2;
    static constexpr float mostSoftBelow = 0.15f;
    static constexpr float leastSoftBelow = 0.007f;
    static constexpr double secondsOfStart = 0.001;

    struct Steps {
        float softened;
        float firstRounded;
        float secondRounded;
        float louder;
        float quieter;
        float dark;
        float bright;
        float direct;
        float still;
        float dull;
        float power;
        float sudden;
    };

    explicit ReferenceFuzzRates(double sampleRate)
        : momentsInFrame(HigherRate::momentsInFrame(sampleRate))
        , momentsInSecond(static_cast<double>(momentsInFrame) * sampleRate)
        , framesOfRest(static_cast<int>(restSeconds * sampleRate))
    {
        const auto shareOfWay = [](double part) { return static_cast<float>(1 - std::exp(-part)); };
        const double turnOfMoment = 2 * std::numbers::pi / momentsInSecond;
        const double turnOfFrame = 2 * std::numbers::pi / sampleRate;
        steps = {.softened = shareOfWay(turnOfMoment * softenedAbove),
            .firstRounded = shareOfWay(turnOfMoment * firstRoundedAbove),
            .secondRounded = shareOfWay(turnOfMoment * secondRoundedAbove),
            .louder = shareOfWay(1 / (secondsToGetLouder * momentsInSecond)),
            .quieter = shareOfWay(1 / (secondsToGetQuieter * momentsInSecond)),
            .dark = shareOfWay(turnOfMoment * darkBelow),
            .bright = shareOfWay(turnOfMoment * brightAbove),
            .direct = shareOfWay(turnOfMoment * letOutAbove),
            .still = shareOfWay(turnOfFrame * letOutAbove),
            .dull = shareOfWay(turnOfFrame * heardMoreAbove),
            .power = shareOfWay(1 / (secondsOfLoudness * sampleRate)),
            .sudden = shareOfWay(1 / (secondsOfStart * sampleRate))};
    }

    ReferenceFuzzKnobs knobsFor(float drive, float fuzz, float tone, float volume) const
    {
        drive /= 100;
        fuzz /= 100;
        tone /= 100;
        constexpr float allDirt = 0.4f;
        const float way = std::min(drive / allDirt, 1.0f);
        const float dirt = way * way * (3 - 2 * way);
        constexpr float octavesPerDecibel = 0.16609640f;
        const float gain = std::exp2(octavesPerDecibel * volume);
        const float torn = fuzz * (2 - fuzz);
        const double thinned = thinnedBelow * std::pow(tornThinnedBelow / thinnedBelow, static_cast<double>(torn));
        return {.clean = gain * (1 - dirt),
            .dirty = gain * dirt,
            .firstGain = leastGain * std::pow(mostGain / leastGain, drive) + tornGain * torn,
            .softBelow = mostSoftBelow * std::pow(leastSoftBelow / mostSoftBelow, drive),
            .gapAbove = widestAbove * torn,
            .gapBelow = widestBelow * torn,
            .thinnedStep = static_cast<float>(1 - std::exp(-2 * std::numbers::pi * thinned / momentsInSecond)),
            .thinning = std::lerp(thinning, tornThinning, torn),
            .dark = std::lerp(1.0f, darkInBright, tone),
            .bright = mostBright * tone};
    }

    std::size_t momentsInFrame;
    double momentsInSecond;
    int framesOfRest;
    Steps steps;
};

class ReferenceFuzzes {
public:
    static constexpr std::size_t mostFrames = HigherRate::mostFrames;
    using Knobs = ReferenceFuzzKnobs;
    using Rates = ReferenceFuzzRates;

    struct Stretch {
        std::array<Lanes, mostFrames> sounds{};
        std::array<Lanes, mostFrames> inside{};
        std::array<Lanes, mostFrames> amounts{};
    };

    void letThrough(Stretch& stretch, std::span<const ReferenceFuzzKnobs> knobs, const ReferenceFuzzRates& rates)
    {
        for (std::size_t start = 0; start < knobs.size();) {
            const std::size_t most = knobs.size() - start;
            std::array<Lanes, mostFrames> heard;
            const std::size_t frames = rests.listen(std::span(stretch.sounds).subspan(start, most),
                std::span(stretch.inside).subspan(start, most), heard, rates.framesOfRest,
                [this](std::size_t lane) { forget(lane); });
            const std::span<const Lanes> amounts = std::span(stretch.amounts).subspan(start, frames);
            const std::span<const ReferenceFuzzKnobs> knobsNow = knobs.subspan(start, frames);
            std::array<Lanes, mostFrames> through;
            higherRate.letThrough(std::span(heard).first(frames), std::span(through).first(frames),
                rates.momentsInFrame, [&](std::span<Lanes> moments) { bendTwice(moments, amounts, knobsNow, rates); });

            const Lanes awake = rests.awake(rates.framesOfRest);
            for (std::size_t frame = 0; frame < frames; ++frame) {
                const Lanes before = stretch.sounds[start + frame];
                const Lanes inside = stretch.inside[start + frame];
                const Lanes clean = heard[frame];
                const Lanes dirty = through[frame];
                Lanes result;
                for (std::size_t lane = 0; lane < laneCount; ++lane) {
                    const float mixed = clean[lane] + inside[lane] * (awake[lane] * dirty[lane] - clean[lane]);
                    result[lane] = inside[lane] != 0 ? mixed : before[lane];
                }
                stretch.sounds[start + frame] = result;
            }
            start += frames;
        }
    }

    bool isSilent(const ReferenceFuzzRates& rates) const { return rests.isAllAtRest(rates.framesOfRest); }

private:
    struct Loudness {
        Lanes still{};
        Lanes dull{};
        Lanes power{};
    };

    struct State {
        Lanes low{};
        Lanes softened{};
        Lanes peak{};
        Lanes level{};
        SoftBend above;
        SoftBend below;
        Lanes first{};
        SoftBend second;
        Lanes both{};
        Lanes dark{};
        Lanes belowBright{};
        Lanes direct{};
        Loudness in;
        Loudness out;
        Lanes suddenIn{};
        Lanes driven{};
    };

    static Lanes evenedOut(const State& now, const ReferenceFuzzKnobs& knobs)
    {
        constexpr float usualLevel = 0.3f;
        constexpr float holding = 0.8f;
        constexpr float letsGoBelow = 0.003f * 0.003f;
        constexpr float startCounts = 0.5f;
        constexpr float leastOut = 0.01f;
        constexpr float faintest = 1e-9f;
        Lanes result;
        for (std::size_t lane = 0; lane < laneCount; ++lane) {
            const float start = startCounts * now.suddenIn[lane];
            const float power = now.in.power[lane] < start ? start : now.in.power[lane];
            const float level = std::sqrt(power);
            const float held = (usualLevel + knobs.softBelow) / (level + knobs.softBelow);
            const float wanted = level * (1 + holding * (held - 1) * power / (power + letsGoBelow));
            const float driven = now.driven[lane];
            result[lane] = wanted * std::sqrt(driven / (now.out.power[lane] + leastOut * driven + faintest));
        }
        return result;
    }

    void bendTwice(std::span<Lanes> moments, std::span<const Lanes> amounts,
        std::span<const ReferenceFuzzKnobs> knobs, const ReferenceFuzzRates& rates)
    {
        constexpr float secondGain = 8;
        constexpr float highsCount = 0.58f;
        State now = state;
        const ReferenceFuzzRates::Steps steps = rates.steps;
        for (std::size_t frame = 0; frame < knobs.size(); ++frame) {
            const ReferenceFuzzKnobs all = knobs[frame];
            const Lanes amount = amounts[frame];
            const Lanes even = evenedOut(now, all);
            Lanes gapAbove;
            Lanes gapBelow;
            Lanes rest;
            for (std::size_t lane = 0; lane < laneCount; ++lane) {
                gapAbove[lane] = all.firstGain * all.gapAbove * now.level[lane];
                gapBelow[lane] = all.firstGain * all.gapBelow * now.level[lane];
                rest[lane] = SoftBend::of(gapBelow[lane]) - SoftBend::of(gapAbove[lane]);
                now.above.startAt(lane, all.firstGain * now.softened[lane] - gapAbove[lane]);
                now.below.startAt(lane, all.firstGain * now.softened[lane] + gapBelow[lane]);
            }

            Lanes in{};
            Lanes out{};
            for (Lanes& moment : moments.subspan(rates.momentsInFrame * frame, rates.momentsInFrame)) {
                const Lanes sound = moment;
                Lanes result;
                for (std::size_t lane = 0; lane < laneCount; ++lane) {
                    now.low[lane] += all.thinnedStep * (sound[lane] - now.low[lane]);
                    const float thinned = sound[lane] - all.thinning * now.low[lane];
                    now.softened[lane] += steps.softened * (thinned - now.softened[lane]);
                    const float height = std::abs(now.softened[lane]);
                    now.peak[lane]
                        += (height > now.peak[lane] ? steps.louder : steps.quieter) * (height - now.peak[lane]);
                    now.level[lane] += steps.louder * (now.peak[lane] - now.level[lane]);

                    const float intoFirst = all.firstGain * now.softened[lane];
                    const float halves = now.above.next(lane, intoFirst - gapAbove[lane])
                        + now.below.next(lane, intoFirst + gapBelow[lane]);
                    now.first[lane] += steps.firstRounded * (0.5f * (halves - rest[lane]) - now.first[lane]);
                    const float bentTwice = now.second.next(lane, secondGain * now.first[lane]);
                    now.both[lane] += steps.secondRounded * (bentTwice - now.both[lane]);

                    now.dark[lane] += steps.dark * (now.both[lane] - now.dark[lane]);
                    now.belowBright[lane] += steps.bright * (now.both[lane] - now.belowBright[lane]);
                    const float voiced
                        = all.dark * now.dark[lane] + all.bright * (now.both[lane] - now.belowBright[lane]);
                    out[lane] = voiced;

                    const float evened = even[lane] * voiced;
                    now.direct[lane] += steps.direct * (evened - now.direct[lane]);
                    const float through = all.clean * sound[lane] + all.dirty * (evened - now.direct[lane]);
                    result[lane] = sound[lane] + amount[lane] * (through - sound[lane]);
                }
                in = sound;
                moment = result;
            }

            const auto measure = [&](Loudness& loudness, const Lanes& sound) {
                Lanes power;
                for (std::size_t lane = 0; lane < laneCount; ++lane) {
                    loudness.still[lane] += steps.still * (sound[lane] - loudness.still[lane]);
                    const float moving = sound[lane] - loudness.still[lane];
                    loudness.dull[lane] += steps.dull * (moving - loudness.dull[lane]);
                    const float heard = moving + highsCount * (moving - loudness.dull[lane]);
                    power[lane] = heard * heard;
                    loudness.power[lane] += steps.power * (power[lane] - loudness.power[lane]);
                }
                return power;
            };
            measure(now.out, out);
            const Lanes powerIn = measure(now.in, in);
            const float gain = all.firstGain * secondGain;
            for (std::size_t lane = 0; lane < laneCount; ++lane) {
                now.suddenIn[lane] += steps.sudden * (powerIn[lane] - now.suddenIn[lane]);
                const float reach = gain * gain * now.suddenIn[lane];
                now.driven[lane] += steps.power * (reach / (1 + reach) - now.driven[lane]);
            }
        }
        state = now;
    }

    void forget(std::size_t lane)
    {
        higherRate.forget(lane);
        for (Lanes* each : {&state.low, &state.softened, &state.peak, &state.level, &state.first, &state.both,
                 &state.dark, &state.belowBright, &state.direct, &state.in.still, &state.in.dull, &state.in.power,
                 &state.out.still, &state.out.dull, &state.out.power, &state.suddenIn, &state.driven})
            (*each)[lane] = 0;
        for (SoftBend* each : {&state.above, &state.below, &state.second})
            each->startAt(lane, 0);
    }

    LaneRests rests;
    HigherRate higherRate;
    State state;
};

class ReferenceFuzzEffect {
public:
    explicit ReferenceFuzzEffect(double sampleRate) : way(sampleRate, fullLevel)
    {
        drive.jumpTo(settings.drive.now);
        fuzz.jumpTo(settings.fuzz.now);
        tone.jumpTo(settings.tone.now);
        volume.jumpTo(settings.volume.now);
        settled = knobsNow();
    }

    void follow(const HeardFuzz& wanted, const Amounts& amounts)
    {
        if (wanted != settings) {
            settings = wanted;
            const int frames = way.framesOfMove();
            drive.follow(withinRange<FuzzDrive>(wanted.drive), frames);
            fuzz.follow(withinRange<FuzzAmount>(wanted.fuzz), frames);
            tone.follow(withinRange<FuzzTone>(wanted.tone), frames);
            volume.follow(withinRange<FuzzVolume>(wanted.volume, 2), frames);
        }
        if (!way.isAnyUsed()) {
            for (SmoothGain* value : {&drive, &fuzz, &tone, &volume})
                value->arrive();
            settled = knobsNow();
            way.arrive();
        }
        way.follow(amounts);
    }

    void letThrough(const TrackBlocks& tracks)
    {
        way.letThrough(tracks, [this] {
            if (!(drive.isStill() && fuzz.isStill() && tone.isStill() && volume.isStill())) {
                for (SmoothGain* value : {&drive, &fuzz, &tone, &volume})
                    value->next();
                settled = knobsNow();
            }
            return settled;
        });
    }

private:
    ReferenceFuzzKnobs knobsNow() const
    {
        return way.rates().knobsFor(drive.now(), fuzz.now(), tone.now(), volume.now());
    }

    TracksInLanes<ReferenceFuzzes> way;
    HeardFuzz settings = asHeard(Fuzz{});
    SmoothGain drive;
    SmoothGain fuzz;
    SmoothGain tone;
    SmoothGain volume;
    ReferenceFuzzKnobs settled;
};

} // namespace

TEST_CASE("Fuzz at Octave 0% and Starve 0% matches the pre-change reference bit for bit")
{
    struct Case {
        double rate;
        int drive;
        int fuzz;
        int tone;
        int volume;
        float amount;
    };
    constexpr std::array<Case, 9> cases{{
        {44100.0, 0, 0, 50, 0, 1.0f},
        {44100.0, 60, 40, 20, -6, 0.75f},
        {48000.0, 60, 0, 50, 0, 1.0f},
        {48000.0, 85, 80, 80, 6, 0.5f},
        {48000.0, 100, 100, 0, -3, 1.0f},
        {48000.0, 25, 65, 100, 3, 0.35f},
        {88200.0, 60, 30, 50, 0, 1.0f},
        {96000.0, 75, 50, 30, -3, 0.8f},
        {192000.0, 50, 70, 60, 9, 0.6f},
    }};
    constexpr int frames = 2048;
    constexpr int block = 128;
    for (const Case& item : cases) {
        CAPTURE(item.rate);
        CAPTURE(item.drive);
        CAPTURE(item.fuzz);
        CAPTURE(item.tone);
        CAPTURE(item.volume);
        CAPTURE(item.amount);
        Tracks actual(frames);
        Tracks expected(frames);
        for (std::size_t track = 0; track < trackCount; ++track) {
            const auto left = actual.left(track);
            const auto right = actual.right(track);
            for (int frame = 0; frame < frames; ++frame) {
                const auto place = static_cast<std::size_t>(frame);
                const std::uint64_t seed = (static_cast<std::uint64_t>(track) << 40)
                    | (static_cast<std::uint64_t>(frame) << 8);
                left[place] = fullLevel * integerNoise(seed ^ 0xA5A5A5A5ULL);
                right[place] = fullLevel * integerNoise(seed ^ 0x5A5A5A5AULL);
            }
            std::ranges::copy(left, expected.left(track).begin());
            std::ranges::copy(right, expected.right(track).begin());
        }

        FuzzEffect effect(item.rate);
        ReferenceFuzzEffect reference(item.rate);
        const HeardFuzz settings = asHeard(Fuzz{.drive = FuzzDrive{item.drive},
            .fuzz = FuzzAmount{item.fuzz},
            .tone = FuzzTone{item.tone},
            .volume = FuzzVolume{2 * item.volume},
            .octave = FuzzOctave{0},
            .starve = FuzzStarve{0}});
        const Amounts amounts = allTracks(item.amount);
        for (int start = 0; start < frames; start += block) {
            const int count = std::min(block, frames - start);
            effect.follow(settings, amounts);
            reference.follow(settings, amounts);
            effect.letThrough(actual.part(start, count));
            reference.letThrough(expected.part(start, count));
        }

        const Sound actualOut = actual.everything();
        const Sound expectedOut = expected.everything();
        REQUIRE(actualOut.size() == expectedOut.size());
        std::size_t differingBits = 0;
        for (std::size_t sample = 0; sample < actualOut.size(); ++sample) {
            std::uint32_t actualBits = 0;
            std::uint32_t expectedBits = 0;
            std::memcpy(&actualBits, &actualOut[sample], sizeof(actualBits));
            std::memcpy(&expectedBits, &expectedOut[sample], sizeof(expectedBits));
            if (actualBits != expectedBits)
                ++differingBits;
        }
        CHECK(differingBits == 0);
    }
}

TEST_CASE("Octave adds clean upper-octave fuzz shimmer on leads, basses, and fifths without harsh aliasing")
{
    // Single-note lead (200 Hz sine): Octave lifts the 2nd harmonic dramatically and monotonically.
    const auto secondHarmonicAt = [](float octave, Wave wave = Wave::sine, int times = 2, int stretch = 480) {
        const Sound input = tone(wave, times, stretch, -6, 120);
        const Sound out = afterwards(input, {.drive{70}, .fuzz{0}, .tone{55}, .octave{octave}});
        const auto tones = tonesOf(out, stretch);
        const double dc = inDecibels(std::abs(tones[0]) / fullLevel);
        CHECK(dc < -70);
        const auto harmonics = harmonicsOf(out, times, stretch, 6);
        return harmonics[1]; // 2nd harmonic relative to fundamental, in dB.
    };
    const double oct0 = secondHarmonicAt(0);
    const double oct40 = secondHarmonicAt(40);
    const double oct80 = secondHarmonicAt(80);
    const double oct100 = secondHarmonicAt(100);
    MESSAGE("values: 200 Hz sine 2nd harmonic at Octave 0, 40, 80, 100%: ", oct0, ", ", oct40, ", ", oct80, ", ",
        oct100, " dB");
    CHECK(oct0 < -70);
    CHECK(oct40 > -25);
    CHECK(oct80 > oct40 + 4);
    CHECK(oct100 > oct80 + 4);
    CHECK(oct100 > 12); // At 100% Octave on a sine wave, the upper octave strongly dominates the fundamental.

    // Bass (50 Hz saw): Octave adds strong 100 Hz upper-octave energy while keeping level balanced.
    const Sound bass = tone(Wave::saw, 1, 960, -8, 80);
    const Sound bassDry = afterwards(bass, {.drive{70}, .tone{50}, .octave{0}});
    const Sound bassOct = afterwards(bass, {.drive{70}, .tone{50}, .octave{80}});
    const auto bassDryHarm = harmonicsOf(bassDry, 1, 960, 6);
    const auto bassOctHarm = harmonicsOf(bassOct, 1, 960, 6);
    CHECK(bassOctHarm[1] > bassDryHarm[1] + 5);
    CHECK(std::abs(loudnessOf(bassOct) - loudnessOf(bassDry)) < 4.5);

    // Crunchy fifth (200 Hz + 300 Hz): Octave stays well-behaved, zero DC, balanced level.
    const Sound root = tone(Wave::saw, 2, 480, -10, 100);
    const Sound fifth = tone(Wave::saw, 3, 480, -10, 100);
    Sound chord(root.size());
    for (std::size_t i = 0; i < chord.size(); ++i)
        chord[i] = root[i] + fifth[i];
    const Sound chordDry = afterwards(chord, {.drive{70}, .tone{50}, .octave{0}});
    const Sound chordOct = afterwards(chord, {.drive{70}, .tone{50}, .octave{80}});
    CHECK(std::abs(loudnessOf(chordOct) - loudnessOf(chordDry)) < 4.5);
    CHECK(inDecibels(std::abs(tonesOf(chordOct, 480)[0]) / fullLevel) < -70);

    // Aliasing across 44.1 kHz to 192 kHz with high notes and full Drive + Tone + Octave.
    for (const double rate : {44100.0, 48000.0, 96000.0, 192000.0}) {
        CAPTURE(rate);
        const double more = rate >= 80000 ? 15 : 0;
        const int stretch = static_cast<int>(rate / 100);
        const auto worst = [&](int hundreds) {
            double most = -200;
            for (const Wave wave : {Wave::sine, Wave::square, Wave::saw})
                most = std::max(most,
                    falseTones(afterwards(tone(wave, hundreds, stretch, -6),
                                   {.drive{100}, .fuzz{0}, .tone{100}, .octave{80}}, all, rate),
                        hundreds, stretch, rate));
            MESSAGE("values: Octave 80% at ", rate, " Hz, note ", 100 * hundreds, " Hz: ", most, " dB");
            return most;
        };
        CHECK(worst(11) < -68 + more);
        CHECK(worst(23) < -65 + more);
        CHECK(worst(41) < -55 + more);
        CHECK(worst(83) < -42 + more);
    }
}

TEST_CASE("Starve makes decaying notes choke, sputter, and die out to exact silence while loud attacks punch through")
{
    // A 1.2-second decaying saw note (-6 dB down by 42 dB) followed by 0.4 s of silence.
    const int rate = 48000;
    Sound note = tone(Wave::saw, 2, 480, -6, 120);
    for (std::size_t frame = 0; frame < note.size(); ++frame)
        note[frame] *= static_cast<float>(std::pow(10.0, -2.1 * static_cast<double>(frame) / (1.2 * rate)));
    const std::size_t noteEnd = note.size();
    note.resize(noteEnd + static_cast<std::size_t>(0.4 * rate), 0.0f);

    const Sound unstarved = afterwards(note, {.drive{70}, .fuzz{0}, .tone{55}, .starve{0}});
    const Sound dynamicFuzz = afterwards(note, {.drive{70}, .fuzz{80}, .tone{55}, .starve{0}});
    const Sound starved = afterwards(note, {.drive{70}, .fuzz{0}, .tone{55}, .starve{75}});
    const Sound both = afterwards(note, {.drive{70}, .fuzz{40}, .tone{55}, .octave{80}, .starve{75}});

    CHECK(std::ranges::all_of(starved, [](float s) { return std::isfinite(s); }));
    CHECK(std::ranges::all_of(both, [](float s) { return std::isfinite(s); }));
    CHECK(loudest(starved) < 4.0f * fullLevel);
    CHECK(loudest(both) < 4.0f * fullLevel);

    // Loud attack (first 80 ms) punches through strongly.
    const double attackNormal = loudnessOf(std::span(unstarved).subspan(480, 3840));
    const double attackStarved = loudnessOf(std::span(starved).subspan(480, 3840));
    MESSAGE("values: attack loudness normal ", attackNormal, " dB, starved ", attackStarved, " dB");
    CHECK(attackStarved > attackNormal - 4.0);

    // Late decaying tail (0.8 s to 1.15 s) is choked far below both unstarved and dynamic Fuzz.
    const double tailNormal = loudnessOf(std::span(unstarved).subspan(38400, 16800));
    const double tailDynamic = loudnessOf(std::span(dynamicFuzz).subspan(38400, 16800));
    const double tailStarved = loudnessOf(std::span(starved).subspan(38400, 16800));
    MESSAGE("values: late tail normal ", tailNormal, ", dynamic fuzz ", tailDynamic, ", starved ", tailStarved, " dB");
    CHECK(tailStarved < tailNormal - 20.0);
    CHECK(tailStarved < tailDynamic - 18.0);

    // During the sputter transition (0.15 s to 0.85 s), short 10 ms windows show choked dips and sputter bursts
    // (non-monotonic envelope drops and recoveries) rather than a smooth fade.
    std::vector<double> windowPeaks;
    for (std::size_t pos = 7200; pos + 480 <= 40800; pos += 480)
        windowPeaks.push_back(loudest(std::span(starved).subspan(pos, 480)));
    int sputterRecoveries = 0;
    for (std::size_t i = 1; i + 1 < windowPeaks.size(); ++i)
        if (windowPeaks[i] < 0.04 * fullLevel && windowPeaks[i + 1] > windowPeaks[i] * 2.5 + 0.02 * fullLevel)
            ++sputterRecoveries;
    MESSAGE("values: dying-battery sputter recoveries ", sputterRecoveries);
    CHECK(sputterRecoveries >= 1);

    // Exact silence after the note ends, and zero DC offset.
    CHECK(loudest(std::span(starved).last(4800)) == 0.0f);
    CHECK(loudest(std::span(both).last(4800)) == 0.0f);
    const Sound steady = afterwards(tone(Wave::saw, 2, 480, -6, 120), {.drive{70}, .starve{75}});
    CHECK(inDecibels(std::abs(tonesOf(steady, 480)[0]) / fullLevel) < -75);

    // Proper isSilent() / wake-from-rest across 44.1-192 kHz, with identical re-attack after rest.
    for (const double sampleRate : {44100.0, 48000.0, 96000.0, 192000.0}) {
        CAPTURE(sampleRate);
        const int stretch = static_cast<int>(sampleRate / 100);
        const Sound burst = tone(Wave::saw, 2, stretch, -6, 12);
        Sound twice = burst;
        twice.resize(burst.size() + static_cast<std::size_t>(0.3 * sampleRate), 0.0f);
        twice.insert(twice.end(), burst.begin(), burst.end());
        const Sound out = afterwards(twice, {.drive{75}, .octave{80}, .starve{75}}, all, sampleRate);
        CHECK(std::ranges::equal(std::span(out).first(burst.size()), std::span(out).last(burst.size())));
    }
}
