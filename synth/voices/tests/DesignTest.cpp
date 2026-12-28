// The checks of docs/spec/synth-proposal.md that look at the sound as a whole.

#include "synth/instruments/Chords.h"
#include "synth/voices/Filter.h"
#include "synth/voices/tests/Measure.h"
#include "synth/voices/tests/Reference.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <map>
#include <numbers>
#include <ostream>
#include <random>
#include <string>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::measure;

namespace {

constexpr double usualPower = 0.5; ///< Of a note at full velocity, before the mixer.

Values with(const std::map<Control, double>& settings)
{
    Values values;
    for (const auto& [control, value] : settings)
        values[control] = value;
    return values;
}

/// A held note, from 0.1 s after its start.
std::vector<float> heldNote(const Values& settings, int pitch, double seconds)
{
    Recorder recorder({settings.settings()});
    recorder.start({.pitch = Pitch{pitch}, .velocity = Velocity{127}});
    recorder.recordSeconds(0.1 + seconds);
    const auto sound = recorder.sound(0.1);
    return {sound.begin(), sound.end()};
}

/// How far the loudest tone below 18 kHz that is not a harmonic lies below the loudest harmonic, in decibels.
double cleannessOf(const std::vector<float>& sound, double lowestHarmonic)
{
    const std::vector<double> spectrum = spectrumOf(sound);
    const double binsPerHarmonic = lowestHarmonic * 2 * static_cast<double>(spectrum.size()) / sampleRate;
    constexpr double widthOfTone = 5; // In bins, on either side.
    double harmonic = 0;
    double other = 0;
    for (std::size_t bin = 6; bin < spectrum.size() * 18000 / 22050; ++bin) {
        const double place = static_cast<double>(bin);
        const double away = std::abs(place - binsPerHarmonic * std::round(place / binsPerHarmonic));
        double& loudest = away < widthOfTone ? harmonic : other;
        loudest = std::max(loudest, spectrum[bin]);
    }
    return decibels(harmonic) - decibels(other);
}

} // namespace

TEST_CASE("no wave makes a tone that does not belong to it")
{
    for (int number = 0; number <= static_cast<int>(Waveform::metal); ++number) {
        const auto waveform = static_cast<Waveform>(number);
        CAPTURE(number);
        for (const int pitch : {60, 79, 95, 106, 113, 120}) {
            CAPTURE(pitch);
            const double lowest = hertzOf(Pitch{pitch}) * waveOf(waveform).loopsPerCycle;
            if (lowest > 0.45 * sampleRate)
                continue;
            const std::vector<float> sound = heldNote(with({{Control::waveform, number}}), pitch, 0.4);
            CHECK(cleannessOf(sound, lowest) > (waveform == Waveform::metal ? 60 : 80));
        }
    }
}

TEST_CASE("a pulse of any width makes no tone that does not belong to it")
{
    for (const double width : {5.0, 5.3, 6.25, 12.5, 14.0, 25.0, 33.0, 41.7, 49.9})
        for (const int pitch : {60, 79, 95, 106, 113, 120}) {
            CAPTURE(width);
            CAPTURE(pitch);
            const std::vector<float> sound = heldNote(with({{Control::width, width}}), pitch, 0.4);
            CHECK(cleannessOf(sound, hertzOf(Pitch{pitch})) > 80);
        }
}

namespace {

DrawnWave randomWave(std::size_t points)
{
    std::mt19937 dice(static_cast<unsigned>(points));
    DrawnWave wave{"Random " + std::to_string(points), {}};
    for (std::size_t point = 0; point < points; ++point)
        wave.points.push_back(static_cast<std::int16_t>(static_cast<int>(dice() % 20'001) - DrawnWave::highest));
    return wave;
}

/// Some with corners, with a jump, with a constant part, very low, and as wild as can be.
const std::vector<DrawnWave> drawnWaves{{"Hills", {0, 9'000, 2'000, 7'000, 0, -4'000, 0}}, {"Saw", {-10'000, 10'000}},
    {"High up", {9'000, 9'000, 9'900, 9'000, 9'100}}, {"Low", {3, 4, 3, 3, 5}}, {"Spike", {0, 0, 0, 0, 0, 0, 0, 0, 10'000, 0}},
    randomWave(17), randomWave(DrawnWave::mostPoints)};

Settings drawnWith(const DrawnWave& wave, double width)
{
    return {{"waveform", "drawn"}, {"drawn_wave", wave}, {"width", width}};
}

std::vector<float> heldDrawing(const DrawnWave& wave, double width, int pitch, double seconds)
{
    Recorder recorder({drawnWith(wave, width)});
    recorder.start({.pitch = Pitch{pitch}, .velocity = Velocity{127}});
    recorder.recordSeconds(0.1 + seconds);
    const auto sound = recorder.sound(0.1);
    return {sound.begin(), sound.end()};
}

} // namespace

TEST_CASE("a drawn wave makes no tone that does not belong to it")
{
    for (const DrawnWave& wave : drawnWaves)
        for (const double width : {50.0, 12.5})
            for (const int pitch : {60, 95, 113, 120}) {
                CAPTURE(wave.name);
                CAPTURE(width);
                CAPTURE(pitch);
                CHECK(cleannessOf(heldDrawing(wave, width, pitch, 0.4), hertzOf(Pitch{pitch})) > 80);
            }
}

TEST_CASE("a drawn wave is as loud as the others, or quieter when its peak would get too high, and rests around zero")
{
    constexpr double highestPeak = 1.25;
    for (const DrawnWave& wave : drawnWaves)
        for (const double width : {50.0, 12.5}) {
            CAPTURE(wave.name);
            CAPTURE(width);
            const auto sound = heldDrawing(wave, width, Pitch::lowest, 1);
            const double level = decibels(powerOf(sound) / usualPower);
            CHECK(level < 0.2);
            // The wildest one has a part of its peak in harmonics that are too high for the sample rate.
            CHECK((level > -0.5 || peakOf(sound) > 0.8 * highestPeak));
            double sum = 0;
            for (const float sample : sound)
                sum += double{sample};
            CHECK(std::abs(sum / static_cast<double>(sound.size())) < 0.01);
            for (const int pitch : {48, 72, 96, 120})
                CHECK(peakOf(heldDrawing(wave, width, pitch, 0.1)) < 1.1 * highestPeak);
        }
}

TEST_CASE("a narrow wave is as loud as the others, or quieter when its peak would get too high")
{
    constexpr double highestPeak = 1.25;
    for (int number = 0; number <= static_cast<int>(Waveform::metal); ++number)
        for (const double width : {5.0, 12.5, 25.0}) {
            CAPTURE(number);
            CAPTURE(width);
            const auto sound = heldNote(with({{Control::waveform, number}, {Control::width, width}}), Pitch::lowest, 1);
            const double level = decibels(powerOf(sound) / usualPower);
            CHECK(level < 0.2);
            CHECK((level > -0.5 || peakOf(sound) > 0.95 * highestPeak));
        }
}

TEST_CASE("a narrow pulse is quieter than the other waves, because its peak would get too high")
{
    const std::map<double, double> quieterBy{{50, 0}, {37, 0}, {25, 0}, {17, 0}, {12.5, 1.4}, {6.25, 4.7}, {5, 5.8}};
    for (const auto& [width, reduction] : quieterBy) {
        CAPTURE(width);
        const double level = decibels(powerOf(heldNote(with({{Control::width, width}}), 60, 1)) / usualPower);
        CHECK(std::abs(level + reduction) < 0.1);
    }
}

TEST_CASE("every wave and every chord is about as loud as the others")
{
    const std::map<Waveform, double> quieterBy{{Waveform::voice, 2.3}};
    for (int number = 0; number < static_cast<int>(Waveform::count); ++number) {
        CAPTURE(number);
        const auto reduction = quieterBy.find(static_cast<Waveform>(number));
        const double wanted = reduction == quieterBy.end() ? 0 : -reduction->second;
        const double level = decibels(powerOf(heldNote(with({{Control::waveform, number}}), 60, 1)) / usualPower);
        CHECK(std::abs(level - wanted) < 1.5);
    }
    for (int chord = 0; chord < static_cast<int>(Chord::count); ++chord) {
        CAPTURE(chord);
        CHECK(std::abs(decibels(powerOf(heldNote(with({{Control::chord, chord}}), 60, 1)) / usualPower)) < 1.5);
    }
}

TEST_CASE("a chord sounds all of its notes at the same level, and the sub adds one below")
{
    for (int number = 0; number < static_cast<int>(Chord::count); ++number) {
        CAPTURE(number);
        const std::span<const int> notes = chordNotes(static_cast<Chord>(number));
        const std::vector<float> sound = heldNote(with({{Control::waveform, 0}, {Control::chord, number}}), 60, 1);
        const double each = std::numbers::sqrt2 / 2 / std::sqrt(static_cast<double>(notes.size()));
        for (const int note : notes) {
            CAPTURE(note);
            const double hertz = hertzOf(Pitch{60 + note});
            CHECK(levelAt(sound, hertz) == doctest::Approx(each).epsilon(0.02));
            CHECK(std::abs(centsBetween(hertzNear(sound, hertz), hertz)) < 1);
        }
        CHECK(levelAt(sound, hertzOf(Pitch{61})) < 0.01);
        CHECK(levelAt(sound, hertzOf(Pitch{48})) < 0.01);
    }
    const std::vector<float> withSub = heldNote(with({{Control::waveform, 0}, {Control::subLevel, 100}}), 60, 1);
    CHECK(levelAt(withSub, hertzOf(Pitch{48})) == doctest::Approx(4 / std::numbers::pi * usualPower / std::numbers::sqrt2).epsilon(0.02));
}

TEST_CASE("the filter works on a whole tick like on its samples one by one, to the last bit")
{
    Filter whole, single;
    for (Filter* one : {&whole, &single}) {
        one->prepare(sampleRate);
        one->start(std::array{1.0, 0.0, 0.0}, 800, 0.3);
    }
    std::mt19937 dice(5);
    std::uniform_real_distribution<double> share(0, 1);
    for (int tick = 0; tick < 300; ++tick) {
        const std::array shares{share(dice), share(dice), share(dice)};
        const double cutoff = 30 * std::exp2(9 * share(dice)), resonance = tick % 3 == 0 ? 0.8 : share(dice);
        std::vector<double> sound(static_cast<std::size_t>(tick % 5 == 0 ? 3 : longestTick)), wanted;
        for (Filter* one : {&whole, &single})
            one->beginTick(shares, cutoff, resonance, static_cast<int>(sound.size()));
        for (double& sample : sound) {
            sample = 2 * share(dice) - 1;
            wanted.push_back(single.next(sample));
        }
        whole.process(sound);
        CHECK(sound == wanted);
    }
}

TEST_CASE("the filter takes 3 dB away at the cutoff, and 12 dB more with every octave")
{
    const auto levelAtHertz = [](FilterType type, double hertz) {
        std::array<double, 3> shares{};
        shares[static_cast<std::size_t>(type)] = 1;
        Filter filter;
        filter.prepare(sampleRate);
        filter.start(shares, 1000, 0);
        std::vector<float> sound(static_cast<std::size_t>(framesIn(0.5)));
        for (std::size_t frame = 0; frame < sound.size(); ++frame)
            sound[frame] = static_cast<float>(
                filter.next(std::sin(2 * std::numbers::pi * hertz * static_cast<double>(frame) / sampleRate)));
        return decibels(levelAt(std::span(sound).last(sound.size() / 2), hertz));
    };
    for (const FilterType type : {FilterType::low, FilterType::high}) {
        const double octave = type == FilterType::low ? 2 : 0.5; // Towards the side that it takes away.
        CHECK(std::abs(levelAtHertz(type, 1000 / std::pow(octave, 4))) < 0.1);
        CHECK(levelAtHertz(type, 1000) == doctest::Approx(-3).epsilon(0.05));
        const double secondOctave = levelAtHertz(type, 1000 * octave) - levelAtHertz(type, 1000 * octave * octave);
        CHECK(std::abs(secondOctave - 12) < 1.5);
    }
    CHECK(levelAtHertz(FilterType::band, 1000) == doctest::Approx(-3).epsilon(0.05));
    CHECK(levelAtHertz(FilterType::band, 100) < -17);
    CHECK(levelAtHertz(FilterType::band, 10000) < -17);
}

TEST_CASE("no control clicks when it goes from one end to the other")
{
    // Above what the sound itself has up there. The mixer turns it down by 12 dB, so -50 dBFS would be 0.0126.
    constexpr double limit = 0.005;
    const auto highsAround = [](const Values& before, const Values& after, int pitch, int offset) {
        Recorder recorder({before.settings()});
        recorder.start({.pitch = Pitch{pitch}, .velocity = Velocity{127}});
        recorder.record(4000 + 17 * offset);
        recorder.set(1, after.settings());
        recorder.recordSeconds(0.15);
        return clickIn(recorder.sound(0.05));
    };
    const std::vector<Values> sounds{
        with({{Control::waveform, 0}, {Control::release, 100}}),
        with({{Control::waveform, 0}, {Control::subLevel, 0}, {Control::cutoff, 800}, {Control::sweepToCutoff, 1},
            {Control::lfoAmount, 60}, {Control::lfoTarget, 2}, {Control::lfoHz, 9}}),
    };
    for (std::size_t sound = 0; sound < sounds.size(); ++sound)
        for (const ControlInfo& info : controlTable()) {
            if (info.control == Control::waveform) // Other waves are brighter by themselves. They have a test of their own.
                continue;
            CAPTURE(sound);
            CAPTURE(info.id);
            Values low = sounds[sound];
            Values high = sounds[sound];
            low[info.control] = info.lowest;
            high[info.control] = info.highest;
            for (const int pitch : {60, 96}) {
                if (info.control == Control::tune && pitch == 96) // The note itself would go above 8 kHz.
                    continue;
                CAPTURE(pitch);
                const double steady = std::max(highsAround(low, low, pitch, 0), highsAround(high, high, pitch, 0));
                for (int offset = 0; offset < 3; ++offset) {
                    CHECK(highsAround(low, high, pitch, offset) < steady + limit);
                    CHECK(highsAround(high, low, pitch, offset) < steady + limit);
                }
            }
        }
}

TEST_CASE("any sound at any sample rate stays in bounds and ends in exact silence")
{
    std::mt19937 random(5); // The same numbers on every computer.
    const auto pick = [&] { return static_cast<double>(random() % 1001) / 1000; };
    const auto anySound = [&] {
        Values values;
        for (const ControlInfo& info : controlTable())
            values[info.control] = valueAt(info, pick());
        values[Control::release] = 10 + 90 * pick();
        return values;
    };
    for (const double rate : {8000.0, 16000.0, 32000.0, 44100.0, 48000.0, 96000.0, 192000.0})
        for (int number = 0; number < 12; ++number) {
            CAPTURE(rate);
            CAPTURE(number);
            Recorder recorder({anySound().settings()}, rate);
            for (int note = 0; note < 4; ++note) {
                recorder.start({.pitch = Pitch{36 + static_cast<int>(84 * pick())}, .glide = pick() < 0.4});
                recorder.recordSeconds(0.05 * pick());
                recorder.set(1, anySound().settings());
                recorder.recordSeconds(0.05 * pick());
            }
            recorder.release();
            recorder.recordSeconds(0.25);
            CHECK(std::ranges::all_of(recorder.left, [](float sample) { return std::isfinite(sample); }));
            CHECK(peakOf(recorder.left) < 8); // The mixer turns eight tracks down by 12 dB before it adds them up.
            CHECK(recorder.isSilent());
            CHECK(peakOf(recorder.sound(static_cast<double>(recorder.length()) / rate - 0.01)) == 0);
        }
}

TEST_CASE("a track never has more than five voices, however fast the notes come")
{
    std::mt19937 random(6);
    const auto pick = [&](int limit) { return static_cast<int>(random() % static_cast<unsigned>(limit)); };
    Recorder recorder({with({{Control::release, 10000}, {Control::chord, 9}, {Control::subLevel, 50}}).settings()});
    int most = 0;
    for (int event = 0; event < 3000; ++event) {
        const int what = pick(20);
        if (what == 0)
            recorder.cutOff();
        else if (what < 4)
            recorder.release();
        else
            recorder.start({.pitch = Pitch{36 + pick(85)}, .velocity = Velocity{1 + pick(127)}, .glide = pick(4) == 0});
        recorder.record(pick(3) == 0 ? 0 : pick(441));
        most = std::max(most, recorder.activeVoices());
    }
    CHECK(most == 5);
    CHECK(peakOf(recorder.left) < 8);
    recorder.cutOff();
    recorder.record(1000);
    CHECK(recorder.isSilent());
}
