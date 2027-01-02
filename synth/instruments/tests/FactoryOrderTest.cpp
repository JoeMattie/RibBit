#include "synth/instruments/Factory.h"
#include "synth/voices/Voice.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <numbers>
#include <numeric>
#include <sstream>
#include <vector>

using namespace iconsequence;

namespace {

constexpr std::size_t frames = 8192;
constexpr double rate = 48000;

std::vector<std::complex<double>> spectrum(const std::vector<float>& samples)
{
    std::vector<std::complex<double>> bins(frames);
    for (std::size_t i = 0, reversed = 0; i < frames; ++i) {
        const double phase = 2 * std::numbers::pi * static_cast<double>(i) / frames;
        bins[reversed] = samples[i] * (1 - std::cos(phase));
        std::size_t bit = frames / 2;
        while (bit && (reversed & bit)) {
            reversed ^= bit;
            bit /= 2;
        }
        reversed ^= bit;
    }
    for (std::size_t width = 2; width <= frames; width *= 2) {
        const auto step = std::polar(1.0, -2 * std::numbers::pi / static_cast<double>(width));
        for (std::size_t start = 0; start < frames; start += width) {
            std::complex<double> turn = 1;
            for (std::size_t i = start; i < start + width / 2; ++i) {
                const auto other = turn * bins[i + width / 2];
                bins[i + width / 2] = bins[i] - other;
                bins[i] += other;
                turn *= step;
            }
        }
    }
    return bins;
}

double renderedScore(const InstrumentSound& sound)
{
    Voice voice;
    voice.prepare(rate);
    voice.start({.pitch = Pitch{69}, .velocity = Velocity{127}}, sound, 42);
    voice.follow(&sound, rate / 8); // Sixteenth notes at 120 BPM.
    std::vector<float> left(frames), right(frames);
    voice.addTo({left, right});
    for (std::size_t i = 0; i < frames; ++i)
        left[i] = (left[i] + right[i]) / 2;

    const double pitch = sound[Control::tune] + sound[Control::fineTune] / 100.0;
    const double fundamental = 440 * std::exp2(pitch / 12) * frames / rate;
    const auto bins = spectrum(left);
    double total = 0, upper = 0, odd = 0, stray = 0, logPower = 0;
    for (std::size_t i = 1; i <= frames / 2; ++i) {
        const double power = std::norm(bins[i]);
        const double harmonic = static_cast<double>(i) / fundamental;
        const auto nearest = std::lround(harmonic);
        total += power;
        logPower += std::log(std::max(power, 1e-20));
        if (harmonic >= 3.5)
            upper += power;
        if (std::abs(harmonic - static_cast<double>(nearest)) * fundamental > 2)
            stray += power;
        else if (nearest >= 3 && nearest % 2)
            odd += power;
    }
    REQUIRE(total > 0);
    const double flatness = std::exp(logPower / (frames / 2)) * (frames / 2) / total;
    // A flattened waveform spends more of the note near its peak than a sine does.
    const double peak = loudestSample(left);
    const double rms = std::sqrt(std::inner_product(left.begin(), left.end(), left.begin(), 0.0) / frames);
    const double saturation = std::max(0.0, rms / peak - std::sqrt(0.5));
    return 30 * std::sqrt(upper / total) + 12 * std::sqrt(odd / total) + 16 * std::sqrt(stray / total)
        + 15 * std::sqrt(flatness) + 20 * saturation;
}

double score(const Instrument& instrument)
{
    CAPTURE(instrument.name);
    const InstrumentSound sound{instrument};
    double weighted = 0, gain = 0;
    for (std::size_t i = 0; i < mostOscillators; ++i) {
        const auto* part = sound.oscillator(i);
        if (!part)
            continue;
        const auto& osc = *part;
        const auto kind = osc.wave().kind;
        const bool noise = kind == Wave::Kind::hiss || kind == Wave::Kind::crunch || kind == Wave::Kind::clap;
        const double level = osc[Control::volume] * sound[Control::soundVolume];
        const double motion = std::abs(osc[Control::lfoAmount]) / 5.0 + 2 * std::abs(osc[Control::sweepToCutoff])
            + std::abs(osc[Control::sweepToPitch]) / 3.0;
        weighted += level * (motion + (noise ? 12 : 0) + osc[Control::subLevel] / 10.0);
        gain += level;
    }
    const double drive = std::max(0.0, gain - 1);
    return renderedScore(sound) + weighted / gain + 3 * gain + 6 * drive;
}

} // namespace

TEST_CASE("Factory folders run from clean tones to rough, moving sounds")
{
    const Instrument sine{.controls = {{"waveform", "sine"}}};
    const Instrument triangle{.controls = {{"waveform", "triangle"}, {"cutoff", 800.0}}};
    const Instrument harsh{.controls = {{"waveform", "tear"}, {"lfo_amount", 95.0}, {"sweep_to_pitch", 36.0},
        {"sweep_to_cutoff", -6.0}, {"sub_level", 80.0}, {"volume", 2.0}}};
    CHECK(score(sine) == score(sine));
    CHECK(score(harsh) == score(harsh));
    CHECK(score(sine) < score(triangle));
    CHECK(score(triangle) + 40 < score(harsh));

    const std::array recipes{factory::kick, factory::snare, factory::hat, factory::crash,
                             factory::bass, factory::lead, factory::pad};
    const std::array<std::vector<std::string_view>, 7> additions{{
        {"Kick"},
        {"Snare", "Clap"},
        {"Hat"},
        {"Cymbal"},
        {"Round Bass", "Buzz Bass", "Wobble Bass"},
        {"New Sound", "Square Lead", "Thin Lead", "Slide Lead", "Pluck", "Toy Bell", "Arcade Major",
            "Arcade Minor", "Laser"},
        {"Small Organ", "Slow Choir", "Major Pad", "Minor Pad"},
    }};
    REQUIRE(factoryFolders().size() == recipes.size());
    for (std::size_t f = 0; f < recipes.size(); ++f) {
        const auto& folder = factoryFolders()[f];
        auto original = recipes[f]();
        for (const auto name : additions[f]) {
            const auto& source = builtInPresets();
            const auto found = std::ranges::find_if(source, [name](const Preset& p) { return p.sound.name == name; });
            REQUIRE(found != source.end());
            original.push_back(*found);
        }
        std::vector<double> scores;
        for (const auto& preset : original)
            scores.push_back(std::round(100 * score(preset.sound)));
        std::vector<std::size_t> order(original.size());
        std::iota(order.begin(), order.end(), 0);
        std::stable_sort(order.begin(), order.end(), [&](auto a, auto b) { return scores[a] < scores[b]; });
        std::ostringstream indices;
        for (auto i : order)
            indices << i << ", ";
        INFO(std::string_view(folder.name) << " " << indices.str());
        REQUIRE(folder.presets.size() == original.size());
        for (std::size_t i = 0; i < order.size(); ++i) {
            const auto& expected = original[order[i]];
            const auto& actual = folder.presets[i];
            CAPTURE(i);
            CAPTURE(expected.sound.name);
            CAPTURE(actual.sound.name);
            CHECK(actual.sound == expected.sound);
            CHECK(actual.purpose == expected.purpose);
        }
    }
}
