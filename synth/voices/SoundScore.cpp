#include "synth/voices/SoundScore.h"
#include "synth/voices/Voice.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>
#include <numeric>
#include <vector>

namespace iconsequence {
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
    if (total == 0)
        return 0;
    const double flatness = std::exp(logPower / (frames / 2)) * (frames / 2) / total;
    // A flattened waveform spends more of the note near its peak than a sine does.
    const double peak = loudestSample(left);
    const double rms = std::sqrt(std::inner_product(left.begin(), left.end(), left.begin(), 0.0) / frames);
    const double saturation = std::max(0.0, rms / peak - std::sqrt(0.5));
    return 30 * std::sqrt(upper / total) + 12 * std::sqrt(odd / total) + 16 * std::sqrt(stray / total)
        + 15 * std::sqrt(flatness) + 20 * saturation;
}

} // namespace

double soundScore(const Instrument& instrument)
{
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
    if (gain == 0)
        return 0;
    const double drive = std::max(0.0, gain - 1);
    return renderedScore(sound) + weighted / gain + 3 * gain + 6 * drive;
}

} // namespace iconsequence
