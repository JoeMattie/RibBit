#include "synth/instruments/Waveforms.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>
#include <mutex>
#include <numbers>
#include <vector>

namespace iconsequence {

namespace {

using std::numbers::pi;

using Harmonics = std::vector<Harmonic>;

/// A straight piece of a wave. Time runs from 0 to 1 over the whole loop.
struct Line {
    double fromTime;
    double toTime;
    double fromLevel;
    double toLevel;
};

/// Works out the exact harmonics of a wave made of straight lines.
Harmonics harmonicsOf(const std::vector<Line>& lines)
{
    Harmonics harmonics(WaveTable::mostHarmonics);
    for (std::size_t index = 0; index < harmonics.size(); ++index) {
        const double turns = 2 * pi * static_cast<double>(index + 1);
        for (const Line& line : lines) {
            const double slope = (line.toLevel - line.fromLevel) / (line.toTime - line.fromTime) / turns;
            const double sineFrom = std::sin(turns * line.fromTime);
            const double cosineFrom = std::cos(turns * line.fromTime);
            const double sineTo = std::sin(turns * line.toTime);
            const double cosineTo = std::cos(turns * line.toTime);
            harmonics[index].sine +=
                2 / turns * (line.fromLevel * cosineFrom - line.toLevel * cosineTo + slope * (sineTo - sineFrom));
            harmonics[index].cosine +=
                2 / turns * (line.toLevel * sineTo - line.fromLevel * sineFrom + slope * (cosineTo - cosineFrom));
        }
    }
    return harmonics;
}

Harmonics steps(const std::vector<double>& levels)
{
    std::vector<Line> lines;
    const auto count = static_cast<double>(levels.size());
    for (std::size_t index = 0; index < levels.size(); ++index) {
        const auto place = static_cast<double>(index);
        lines.push_back({place / count, (place + 1) / count, levels[index], levels[index]});
    }
    return harmonicsOf(lines);
}

Harmonics pulse(double highPart)
{
    return harmonicsOf({{0, highPart, 1, 1}, {highPart, 1, -1, -1}});
}

struct Partial {
    std::size_t number;
    double level;
};

Harmonics sines(std::initializer_list<Partial> partials)
{
    Harmonics harmonics;
    for (const Partial& partial : partials) {
        harmonics.resize(std::max(harmonics.size(), partial.number));
        harmonics[partial.number - 1].sine = partial.level;
    }
    return harmonics;
}

Harmonics stairTriangle()
{
    std::vector<double> levels;
    for (int level = 0; level <= 15; ++level)
        levels.push_back(level);
    for (int level = 15; level >= 0; --level)
        levels.push_back(level);
    return steps(levels);
}

/// The first half of a sine wave, then nothing.
Harmonics bump()
{
    Harmonics harmonics(WaveTable::mostHarmonics);
    harmonics[0].sine = 0.5;
    for (std::size_t number = 2; number <= harmonics.size(); number += 2) {
        const auto n = static_cast<double>(number);
        harmonics[number - 1].cosine = -2 / (pi * (n * n - 1));
    }
    return harmonics;
}

/// Two broad humps of harmonics, as a throat makes when it sings "ah".
Harmonics voice()
{
    Harmonics harmonics(16);
    for (std::size_t index = 0; index < harmonics.size(); ++index) {
        const auto n = static_cast<double>(index + 1);
        const auto hump = [n](double middle, double width) { return std::exp(-(n - middle) * (n - middle) / width); };
        harmonics[index].sine = 0.5 / n + hump(4, 3) + 0.5 * hump(10, 6);
    }
    return harmonics;
}

/// The 127 highs and lows of a 7-bit shift register, before they repeat.
Harmonics metal()
{
    std::vector<double> levels;
    unsigned bits = 0b1111111;
    for (int step = 0; step < 127; ++step) {
        levels.push_back(bits & 1 ? 1 : -1);
        const unsigned mixed = (bits ^ bits >> 1) & 1;
        bits = bits >> 1 | mixed << 6;
    }
    return steps(levels);
}

Wave tableOf(const Harmonics& harmonics, double loopsPerCycle = 1)
{
    return {Wave::Kind::table, WaveTable(harmonics), loopsPerCycle};
}

Wave make(Waveform waveform)
{
    switch (waveform) {
    case Waveform::sine:
        return tableOf(sines({{1, 1}}));
    case Waveform::triangle:
        return tableOf(harmonicsOf({{0, 0.25, 0, 1}, {0.25, 0.75, 1, -1}, {0.75, 1, -1, 0}}));
    case Waveform::stairTriangle:
        return tableOf(stairTriangle());
    case Waveform::saw:
        return tableOf(harmonicsOf({{0, 1, -1, 1}}));
    case Waveform::stairSaw:
        return tableOf(steps({0, 1, 2, 3, 4, 5, 6, 7}));
    case Waveform::pulse:
        return {Wave::Kind::pulse, WaveTable(pulse(1.0 / 2))};
    case Waveform::bump:
        return tableOf(bump());
    case Waveform::organ:
        return tableOf(sines({{1, 1}, {2, 0.8}, {4, 0.6}, {8, 0.4}}));
    case Waveform::chime:
        return tableOf(sines({{1, 1}, {4, 0.6}, {7, 0.4}, {11, 0.25}}));
    case Waveform::voice:
        return tableOf(voice());
    case Waveform::tear:
        return tableOf(harmonicsOf({{0, 0.4, -1, 1}, {0.4, 0.8, -1, 1}, {0.8, 1, -1, 0}}));
    case Waveform::metal:
        return tableOf(metal(), 0.5);
    case Waveform::crunch:
        return {Wave::Kind::crunch};
    case Waveform::hiss:
        return {Wave::Kind::hiss};
    case Waveform::clap:
        return {Wave::Kind::clap};
    case Waveform::count:
        break;
    }
    return make(Waveform::sine);
}

/// Builds each part the first time that somebody asks for it. Any thread may ask.
template <typename Part, std::size_t count>
class BuiltWhenAsked {
public:
    template <typename Build>
    const Part& at(std::size_t index, Build build)
    {
        Entry& entry = entries.at(index);
        std::call_once(entry.built, [&] { entry.part = build(); });
        return *entry.part;
    }

private:
    struct Entry {
        std::once_flag built;
        std::optional<Part> part;
    };
    std::array<Entry, count> entries;
};

constexpr std::size_t widthsInCycle = 256;
using GainsOfWidths = std::array<float, widthsInCycle / 2 + 1>;

/// What makes pulses of these widths, made of a saw, as loud as the other waves. The first one is not used.
GainsOfWidths gainsOfPulses(const WaveTable& saw)
{
    constexpr std::size_t places = 16 * WaveTable::mostHarmonics;
    std::vector<float> loop(places);
    for (std::size_t place = 0; place < places; ++place)
        loop[place] = saw.layerFor(0).at(static_cast<double>(place) / places);

    GainsOfWidths gains{};
    for (std::size_t width = 1; width < gains.size(); ++width) {
        const std::size_t further = places - width * places / widthsInCycle;
        double squares = 0;
        float peak = 0;
        for (std::size_t place = 0; place < places; ++place) {
            const float value = loop[(place + further) % places] - loop[place];
            squares += double{value} * double{value};
            peak = std::max(peak, std::abs(value));
        }
        gains[width] = evenGain(std::sqrt(squares / places), peak);
    }
    return gains;
}

} // namespace

const Wave& waveOf(Waveform waveform)
{
    static BuiltWhenAsked<Wave, static_cast<std::size_t>(Waveform::count)> waves;
    return waves.at(static_cast<std::size_t>(waveform), [=] { return make(waveform); });
}

WaveSource pulseOf(double percent)
{
    if (percent == 50)
        return {&*waveOf(Waveform::pulse).table};

    static constexpr std::array narrowWidths{25.0, 12.5, 6.25};
    static BuiltWhenAsked<WaveTable, narrowWidths.size()> narrow;
    for (std::size_t index = 0; index < narrowWidths.size(); ++index)
        if (percent == narrowWidths[index])
            return {&narrow.at(index, [=] { return WaveTable(pulse(percent / 100)); })};

    const WaveTable& saw = *waveOf(Waveform::saw).table;
    static const GainsOfWidths gains = gainsOfPulses(saw);
    const double place = percent / 100 * widthsInCycle;
    const auto below = static_cast<std::size_t>(place);
    const auto between = static_cast<float>(place - static_cast<double>(below));
    return {&saw, 1, percent / 100, std::lerp(gains.at(below), gains.at(below + 1), between)};
}

} // namespace iconsequence
