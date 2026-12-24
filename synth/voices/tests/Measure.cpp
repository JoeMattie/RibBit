#include "synth/voices/tests/Measure.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <complex>
#include <numbers>

namespace iconsequence::measure {

namespace {

using std::numbers::pi;

InstrumentSound soundOf(const Settings& settings)
{
    Instrument instrument;
    for (const auto& [id, setting] : settings)
        instrument.controls[id] = setting.value;
    return InstrumentSound(instrument);
}

/// The Blackman-Harris window hides everything more than 92 dB below a strong tone, and no more.
double window(std::size_t index, std::size_t size)
{
    const double turn = 2 * pi * static_cast<double>(index) / static_cast<double>(size);
    return 0.35875 - 0.48829 * std::cos(turn) + 0.14128 * std::cos(2 * turn) - 0.01168 * std::cos(3 * turn);
}

constexpr double windowAverage = 0.35875;

std::complex<double> toneAt(std::span<const float> sound, double hertz)
{
    std::complex<double> sum = 0;
    for (std::size_t index = 0; index < sound.size(); ++index) {
        const double angle = -2 * pi * hertz * static_cast<double>(index) / sampleRate;
        sum += window(index, sound.size()) * static_cast<double>(sound[index]) * std::polar(1.0, angle);
    }
    return sum * 2.0 / (windowAverage * static_cast<double>(sound.size()));
}

} // namespace

int framesIn(double seconds)
{
    return static_cast<int>(std::lround(seconds * sampleRate));
}

Recorder::Recorder(std::vector<Settings> instruments)
{
    for (const Settings& settings : instruments)
        sounds.push_back(soundOf(settings));
    track.prepare(sampleRate, 0);
}

void Recorder::start(const Note& note)
{
    track.start({note, framesPerStep}, sounds);
}

void Recorder::set(int instrument, const Settings& settings)
{
    sounds.at(static_cast<std::size_t>(instrument - 1)) = soundOf(settings);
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
    const std::size_t from = std::min(left.size(), static_cast<std::size_t>(fromSeconds * sampleRate));
    return std::span(left).subspan(from, std::min(left.size() - from, static_cast<std::size_t>(seconds * sampleRate)));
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

double levelAt(std::span<const float> sound, double hertz)
{
    return std::abs(toneAt(sound, hertz));
}

double hertzNear(std::span<const float> sound, double hertz)
{
    // A tone that is slightly sharp turns ahead of the expected one from the first half to the second.
    const std::size_t half = sound.size() / 2;
    const double seconds = static_cast<double>(half) / sampleRate;
    const double expectedTurn = 2 * pi * hertz * seconds;
    const std::complex<double> first = toneAt(sound.first(half), hertz);
    const std::complex<double> second = toneAt(sound.subspan(half, half), hertz);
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

double clickIn(std::span<const float> sound)
{
    constexpr int reach = 100;
    constexpr double cutoff = 8000 / sampleRate;
    static const std::vector<double> highPass = [] {
        std::vector<double> filter(2 * reach + 1);
        for (int index = -reach; index <= reach; ++index) {
            const double lowPass = index == 0 ? 2 * cutoff : std::sin(2 * pi * cutoff * index) / (pi * index);
            const std::size_t place = static_cast<std::size_t>(index + reach);
            filter[place] = (index == 0 ? 1.0 : 0.0) - lowPass * window(place, filter.size() - 1);
        }
        return filter;
    }();

    double loudest = 0;
    for (std::size_t start = 0; start + highPass.size() <= sound.size(); ++start) {
        double sum = 0;
        for (std::size_t index = 0; index < highPass.size(); ++index)
            sum += highPass[index] * static_cast<double>(sound[start + index]);
        loudest = std::max(loudest, std::abs(sum));
    }
    return loudest;
}

} // namespace iconsequence::measure
