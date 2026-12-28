#include "synth/voices/tests/Measure.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <complex>
#include <numbers>
#include <stdexcept>

namespace iconsequence::measure {

namespace {

using std::numbers::pi;

ControlValues valuesOf(const Settings& settings)
{
    ControlValues values;
    for (const auto& [id, setting] : settings) {
        // The synth skips what it does not know, so a slip in a test would go unnoticed.
        const auto control = findControl(id);
        const bool isWave = id == drawnWaveSetting && std::holds_alternative<DrawnWave>(setting.value);
        if (!isWave && (!control || !valueFrom(controlInfo(*control), setting.value)))
            throw std::invalid_argument("The synth has no such setting: " + id);
        values[id] = setting.value;
    }
    return values;
}

/// The Blackman-Harris window hides everything more than 92 dB below a strong tone, and no more.
double window(std::size_t index, std::size_t size)
{
    const double turn = 2 * pi * static_cast<double>(index) / static_cast<double>(size);
    return 0.35875 - 0.48829 * std::cos(turn) + 0.14128 * std::cos(2 * turn) - 0.01168 * std::cos(3 * turn);
}

constexpr double windowAverage = 0.35875;

std::complex<double> toneAt(std::span<const float> sound, double hertz, double rate)
{
    std::complex<double> sum = 0;
    for (std::size_t index = 0; index < sound.size(); ++index) {
        const double angle = -2 * pi * hertz * static_cast<double>(index) / rate;
        sum += window(index, sound.size()) * static_cast<double>(sound[index]) * std::polar(1.0, angle);
    }
    return sum * 2.0 / (windowAverage * static_cast<double>(sound.size()));
}

} // namespace

int framesIn(double seconds, double rate)
{
    return static_cast<int>(std::lround(seconds * rate));
}

Recorder::Recorder(std::vector<Settings> instruments, double rateToUse)
    : rate(rateToUse), framesPerStep(rateToUse / 8)
{
    for (const Settings& settings : instruments) {
        models.push_back({.name = "Test", .controls = valuesOf(settings)});
        sounds.emplace_back(models.back());
    }
    track.prepare(rate, 0);
}

void Recorder::start(const Note& note, int step)
{
    track.start({note, framesPerStep, step}, sounds);
}

void Recorder::set(int instrument, const Settings& settings)
{
    const auto index = static_cast<std::size_t>(instrument - 1);
    models.at(index).controls = valuesOf(settings);
    sounds.at(index) = InstrumentSound(models[index]);
}

void Recorder::setOscillator(std::size_t number, const std::optional<Settings>& settings)
{
    ControlValues& oscillator = models.front().otherOscillators.at(number - 2);
    if (settings)
        oscillator = valuesOf(*settings);
    oscillator[std::string(oscillatorSwitch)] = settings ? "on" : std::string(oscillatorIsOff);
    sounds.front() = InstrumentSound(models.front());
}

void Recorder::record(int frames)
{
    const std::size_t before = left.size();
    left.resize(before + static_cast<std::size_t>(frames));
    right.resize(left.size());
    track.addTo({std::span(left).subspan(before), std::span(right).subspan(before)}, sounds, framesPerStep);
}

std::span<const float> Recorder::sound(double fromSeconds, double seconds) const
{
    const std::size_t from = std::min(left.size(), static_cast<std::size_t>(fromSeconds * rate));
    return std::span(left).subspan(from, std::min(left.size() - from, static_cast<std::size_t>(seconds * rate)));
}

double hertzOf(Pitch pitch)
{
    return 440 * std::exp2((pitch.value() - 69) / 12.0);
}

double decibels(double ratio)
{
    return 20 * std::log10(std::max(ratio, 1e-12));
}

double centsBetween(double hertz, double wanted)
{
    return 1200 * std::log2(hertz / wanted);
}

double peakOf(std::span<const float> sound)
{
    double peak = 0;
    for (const float sample : sound)
        peak = std::max(peak, std::abs(static_cast<double>(sample)));
    return peak;
}

double powerOf(std::span<const float> sound)
{
    double sum = 0;
    for (const float sample : sound)
        sum += static_cast<double>(sample) * static_cast<double>(sample);
    return std::sqrt(sum / static_cast<double>(sound.size()));
}

double levelAt(std::span<const float> sound, double hertz, double rate)
{
    return std::abs(toneAt(sound, hertz, rate));
}

double hertzNear(std::span<const float> sound, double hertz, double rate)
{
    // A tone that is slightly sharp turns ahead of the expected one from the first half to the second.
    const std::size_t half = sound.size() / 2;
    const double seconds = static_cast<double>(half) / rate;
    const double expectedTurn = 2 * pi * hertz * seconds;
    const std::complex<double> first = toneAt(sound.first(half), hertz, rate);
    const std::complex<double> second = toneAt(sound.subspan(half, half), hertz, rate);
    const double turned = std::arg(second * std::conj(first) * std::polar(1.0, -expectedTurn));
    return hertz + turned / (2 * pi * seconds);
}

std::vector<double> spectrumOf(std::span<const float> sound)
{
    const std::size_t size = std::bit_floor(sound.size());
    std::vector<std::complex<double>> values(size);
    for (std::size_t index = 0; index < size; ++index)
        values[index] = window(index, size) * static_cast<double>(sound[index]);
    addUpHarmonics(values);

    std::vector<double> levels(size / 2);
    for (std::size_t index = 0; index < levels.size(); ++index)
        levels[index] = std::abs(values[index]) * 2 / (windowAverage * static_cast<double>(size));
    return levels;
}

namespace {

enum class Side { highs, lows };

/// Runs forwards when given iterators, and backwards when given reverse iterators.
template <typename Iterator>
void filterOnce(Iterator begin, Iterator end, Side side, double turn, double q)
{
    const double alpha = std::sin(turn) / (2 * q);
    const double cosine = std::cos(turn);
    const double scale = 1 + alpha;
    const double middle = side == Side::highs ? -(1 + cosine) / scale : (1 - cosine) / scale;
    const double outer = std::abs(middle) / 2;
    double in1 = 0, in2 = 0, out1 = 0, out2 = 0;
    for (; begin != end; ++begin) {
        const double in = *begin;
        const double out =
            outer * in + middle * in1 + outer * in2 + 2 * cosine / scale * out1 - (1 - alpha) / scale * out2;
        in2 = in1;
        in1 = in;
        out2 = out1;
        out1 = out;
        *begin = out;
    }
}

std::vector<double> filtered(std::span<const float> sound, Side side, double hertz, double rate)
{
    std::vector<double> result(sound.begin(), sound.end());
    for (int stage = 0; stage < 4; ++stage) {
        const double q = 1 / (2 * std::cos(pi * (2 * stage + 1) / 16));
        filterOnce(result.begin(), result.end(), side, 2 * pi * hertz / rate, q);
        filterOnce(result.rbegin(), result.rend(), side, 2 * pi * hertz / rate, q);
    }
    return result;
}

} // namespace

std::vector<double> highsOf(std::span<const float> sound, double hertz, double rate)
{
    return filtered(sound, Side::highs, hertz, rate);
}

std::vector<double> lowsOf(std::span<const float> sound, double hertz, double rate)
{
    return filtered(sound, Side::lows, hertz, rate);
}

double peakBetweenEnds(std::span<const double> sound, double rate)
{
    const auto end = static_cast<std::size_t>(framesIn(0.005, rate));
    double peak = 0;
    for (std::size_t index = end; index + end < sound.size(); ++index)
        peak = std::max(peak, std::abs(sound[index]));
    return peak;
}

double clickIn(std::span<const float> sound, double rate)
{
    return peakBetweenEnds(highsOf(sound, 8000, rate), rate);
}

} // namespace iconsequence::measure
