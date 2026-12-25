#include "tests/sound/Measuring.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <numbers>
#include <stdexcept>
#include <utility>

namespace iconsequence {

namespace {

enum class Keeps { high, low };

/// One second-order part of a filter.
class FilterPart {
public:
    FilterPart(Keeps keeps, double hertz, double resonance, double sampleRate) : side(keeps == Keeps::high ? 1 : -1)
    {
        const double angle = 2 * std::numbers::pi * hertz / sampleRate;
        const double alpha = std::sin(angle) / (2 * resonance);
        const double scale = 1 + alpha;
        input = (1 + side * std::cos(angle)) / 2 / scale;
        firstBack = 2 * std::cos(angle) / scale;
        secondBack = -(1 - alpha) / scale;
    }

    double next(double sample)
    {
        const double result = input * (sample - side * 2 * in1 + in2) + firstBack * out1 + secondBack * out2;
        in2 = in1;
        in1 = sample;
        out2 = out1;
        out1 = result;
        return result;
    }

private:
    double side, input, firstBack, secondBack;
    double in1 = 0, in2 = 0, out1 = 0, out2 = 0;
};

/// An 8th-order Butterworth filter is four of the second order, with these resonances.
void runThroughButterworth(std::vector<double>& sound, Keeps keeps, double hertz, double sampleRate)
{
    for (const int part : {1, 3, 5, 7}) {
        FilterPart filter(keeps, hertz, 1 / (2 * std::cos(part * std::numbers::pi / 16)), sampleRate);
        for (double& sample : sound)
            sample = filter.next(sample);
    }
}

void runThroughBothWays(std::vector<double>& sound, Keeps keeps, double hertz, double sampleRate)
{
    runThroughButterworth(sound, keeps, hertz, sampleRate);
    std::ranges::reverse(sound);
    runThroughButterworth(sound, keeps, hertz, sampleRate);
    std::ranges::reverse(sound);
}

/// The usual fast Fourier transform, for a length that is a power of two. It works in place, because
/// it runs hundreds of times, also under the slow memory checker.
void transform(std::vector<std::complex<double>>& values)
{
    const std::size_t length = values.size();
    for (std::size_t index = 1, mirrored = 0; index < length; ++index) {
        std::size_t bit = length / 2;
        for (; mirrored & bit; bit /= 2)
            mirrored ^= bit;
        mirrored ^= bit;
        if (index < mirrored)
            std::swap(values[index], values[mirrored]);
    }
    const double step = -2 * std::numbers::pi / static_cast<double>(length);
    std::vector<std::complex<double>> turns;
    for (std::size_t index = 0; index < length / 2; ++index)
        turns.push_back(std::polar(1.0, step * static_cast<double>(index)));

    for (std::size_t half = 1; half < length; half *= 2)
        for (std::size_t start = 0; start < length; start += 2 * half)
            for (std::size_t index = start; index < start + half; ++index) {
                const std::complex<double> turned = turns[(index - start) * (length / 2 / half)] * values[index + half];
                values[index + half] = values[index] - turned;
                values[index] += turned;
            }
}

/// A Blackman-Harris window. What it smears to other frequencies is 92 dB down.
double windowAt(double share)
{
    const double turn = 2 * std::numbers::pi * share;
    return 0.35875 - 0.48829 * std::cos(turn) + 0.14128 * std::cos(2 * turn) - 0.01168 * std::cos(3 * turn);
}

} // namespace

double hertzOfNote(int note)
{
    return 440 * std::pow(2.0, (note - 69) / 12.0);
}

double centsBetween(double hertz, double wanted)
{
    return 1200 * std::log2(hertz / wanted);
}

double decibels(double ratio)
{
    return 20 * std::log10(ratio);
}

doctest::Approx closeTo(double wanted, double share)
{
    // Approx takes its share of the larger of the two values. This way it is never more than that of the wanted one.
    return doctest::Approx(wanted).scale(0).epsilon(share / (1 + share));
}

double loudestIn(std::span<const float> sound)
{
    double loudest = 0;
    for (const float sample : sound)
        loudest = std::max(loudest, std::abs(static_cast<double>(sample)));
    return loudest;
}

double rmsOf(std::span<const float> sound)
{
    double sum = 0;
    for (const float sample : sound)
        sum += static_cast<double>(sample) * sample;
    return std::sqrt(sum / static_cast<double>(sound.size()));
}

std::vector<double> risesIn(std::span<const float> sound)
{
    std::vector<double> rises;
    for (std::size_t frame = 1; frame < sound.size(); ++frame) {
        const double before = sound[frame - 1];
        const double after = sound[frame];
        if (before < 0 && after >= 0)
            rises.push_back(static_cast<double>(frame - 1) + before / (before - after));
    }
    return rises;
}

double hertzIn(std::span<const float> sound, double sampleRate)
{
    const std::vector<double> rises = risesIn(sound);
    if (rises.size() < 2)
        return 0;
    return static_cast<double>(rises.size() - 1) * sampleRate / (rises.back() - rises.front());
}

double cyclesBetween(std::span<const float> sound, double from, double to)
{
    const std::vector<double> rises = risesIn(sound);
    const auto cyclesUntil = [&](double place) {
        const auto next = std::ranges::upper_bound(rises, place);
        if (next == rises.begin() || next == rises.end())
            throw std::runtime_error("The sound does not reach far enough on both sides.");
        const double last = *(next - 1);
        return static_cast<double>(next - rises.begin() - 1) + (place - last) / (*next - last);
    };
    return cyclesUntil(to) - cyclesUntil(from);
}

std::vector<double> envelopeOf(std::span<const float> sine, double hertz, double sampleRate)
{
    // For a sine wave, x[n]^2 - x[n-1] * x[n+1] is its level squared times this.
    const double share = std::pow(std::sin(2 * std::numbers::pi * hertz / sampleRate), 2);
    std::vector<double> levels;
    for (std::size_t frame = 1; frame + 1 < sine.size(); ++frame) {
        const double energy = static_cast<double>(sine[frame]) * sine[frame]
            - static_cast<double>(sine[frame - 1]) * sine[frame + 1];
        levels.push_back(std::sqrt(std::max(0.0, energy / share)));
    }
    return levels;
}

double strayTones(std::span<const float> sound, double hertz, double sampleRate)
{
    constexpr std::size_t length = 32768;
    std::vector<std::complex<double>> values;
    for (std::size_t frame = 0; frame < length; ++frame)
        values.push_back(sound[frame] * windowAt(static_cast<double>(frame) / length));
    transform(values);

    const double hertzPerPlace = sampleRate / length;
    const double highest = std::min(18000.0, sampleRate / 2);
    double loudestStray = 0;
    double loudestInTune = 0;
    for (std::size_t place = 0; static_cast<double>(place) * hertzPerPlace < highest; ++place) {
        const double here = static_cast<double>(place) * hertzPerPlace;
        const double multiple = std::round(here / hertz);
        const bool isInTune = multiple >= 1 && std::abs(here - multiple * hertz) < 6 * hertzPerPlace;
        double& loudest = isInTune ? loudestInTune : loudestStray;
        loudest = std::max(loudest, std::abs(values[place]));
    }
    return decibels(loudestStray / loudestInTune);
}

std::vector<double> above8kHz(std::span<const float> sound, double sampleRate)
{
    std::vector<double> rest(sound.begin(), sound.end());
    runThroughBothWays(rest, Keeps::high, 8000, sampleRate);
    return rest;
}

std::vector<double> below8kHz(std::span<const float> sound, double sampleRate)
{
    std::vector<double> rest(sound.begin(), sound.end());
    runThroughBothWays(rest, Keeps::low, 8000, sampleRate);
    return rest;
}

std::vector<double> levelsNear(std::span<const float> sound, double hertz, double width, double sampleRate)
{
    // Turning the sound backwards at this frequency moves the part around it down to 0 Hz.
    std::vector<double> along, across;
    for (std::size_t frame = 0; frame < sound.size(); ++frame) {
        const double angle = 2 * std::numbers::pi * hertz * static_cast<double>(frame) / sampleRate;
        along.push_back(2 * sound[frame] * std::cos(angle));
        across.push_back(2 * sound[frame] * std::sin(angle));
    }
    runThroughBothWays(along, Keeps::low, width, sampleRate);
    runThroughBothWays(across, Keeps::low, width, sampleRate);
    std::ranges::transform(
        along, across, along.begin(), [](double one, double other) { return std::hypot(one, other); });
    return along;
}

} // namespace iconsequence
