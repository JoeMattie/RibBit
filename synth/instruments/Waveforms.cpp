#include "synth/instruments/Waveforms.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <initializer_list>
#include <mutex>
#include <numbers>
#include <utility>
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

std::vector<Line> steps(const std::vector<double>& levels)
{
    std::vector<Line> lines;
    const auto count = static_cast<double>(levels.size());
    for (std::size_t index = 0; index < levels.size(); ++index) {
        const auto place = static_cast<double>(index);
        lines.push_back({place / count, (place + 1) / count, levels[index], levels[index]});
    }
    return lines;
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

std::vector<double> stairTriangleLevels()
{
    std::vector<double> levels;
    for (int level = 0; level <= 15; ++level)
        levels.push_back(level);
    for (int level = 15; level >= 0; --level)
        levels.push_back(level);
    return levels;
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
std::vector<double> metalLevels()
{
    std::vector<double> levels;
    unsigned bits = 0b1111111;
    for (int step = 0; step < 127; ++step) {
        levels.push_back(bits & 1 ? 1 : -1);
        const unsigned mixed = (bits ^ bits >> 1) & 1;
        bits = bits >> 1 | mixed << 6;
    }
    return levels;
}

/// What a wave is made of: straight lines, or else sines.
struct Recipe {
    std::vector<Line> lines = {};
    Harmonics sines = {};
    bool restsInSecondHalf = false; ///< Only for sines.
    double cyclesInLoop = 1;
};

Recipe recipeOf(Waveform waveform)
{
    switch (waveform) {
    case Waveform::sine:
    case Waveform::drawn:
        return {.sines = sines({{1, 1}})};
    case Waveform::triangle:
        return {.lines = {{0, 0.25, 0, 1}, {0.25, 0.75, 1, -1}, {0.75, 1, -1, 0}}};
    case Waveform::stairTriangle:
        return {.lines = steps(stairTriangleLevels())};
    case Waveform::saw:
        return {.lines = {{0, 1, -1, 1}}};
    case Waveform::stairSaw:
        return {.lines = steps({0, 1, 2, 3, 4, 5, 6, 7})};
    case Waveform::pulse:
        return {.lines = {{0, 0.5, 1, 1}, {0.5, 1, -1, -1}}};
    case Waveform::bump:
        return {.sines = sines({{1, 1}}), .restsInSecondHalf = true};
    case Waveform::organ:
        return {.sines = sines({{1, 1}, {2, 0.8}, {4, 0.6}, {8, 0.4}})};
    case Waveform::chime:
        return {.sines = sines({{1, 1}, {4, 0.6}, {7, 0.4}, {11, 0.25}})};
    case Waveform::voice:
        return {.sines = voice()};
    case Waveform::tear:
        return {.lines = {{0, 0.4, -1, 1}, {0.4, 0.8, -1, 1}, {0.8, 1, -1, 0}}};
    case Waveform::metal:
        return {.lines = steps(metalLevels()), .cyclesInLoop = 2};
    case Waveform::crunch:
    case Waveform::hiss:
    case Waveform::clap:
    case Waveform::count:
        break;
    }
    return {};
}

Wave make(Waveform waveform)
{
    if (waveform == Waveform::crunch)
        return {Wave::Kind::crunch};
    if (waveform == Waveform::hiss)
        return {Wave::Kind::hiss};
    if (waveform == Waveform::clap)
        return {Wave::Kind::clap};

    const Recipe recipe = recipeOf(waveform);
    const Harmonics harmonics = recipe.restsInSecondHalf ? bump()
        : recipe.lines.empty()                           ? recipe.sines
                                                         : harmonicsOf(recipe.lines);
    const auto kind = waveform == Waveform::pulse ? Wave::Kind::pulse : Wave::Kind::table;
    return {kind, WaveTable(harmonics), 1 / recipe.cyclesInLoop};
}

/// The other way round than bent(): where a place of the wave as it is comes to lie. Halves are counted from the start
/// of the loop, and a cycle has two.
double unbent(double halves, double width)
{
    const double cycle = std::floor(halves / 2);
    const double inside = halves - 2 * cycle;
    return cycle + (inside < 1 ? inside * width : width + (inside - 1) * (1 - width));
}

/// Lines stay straight, apart from a bend in the middle and at the end of each cycle.
std::vector<Line> bentLines(const std::vector<Line>& lines, double cyclesInLoop, double width)
{
    constexpr double roundingError = 1e-9;
    std::vector<Line> pieces;
    for (const Line& line : lines) {
        const double end = line.toTime * 2 * cyclesInLoop;
        double from = line.fromTime * 2 * cyclesInLoop;
        const double start = from;
        while (from < end - roundingError) {
            const double to = std::min(end, std::floor(from + roundingError) + 1);
            const auto levelAt = [&](double halves) {
                return std::lerp(line.fromLevel, line.toLevel, (halves - start) / (end - start));
            };
            pieces.push_back({unbent(from, width) / cyclesInLoop, unbent(to, width) / cyclesInLoop, levelAt(from), levelAt(to)});
            from = to;
        }
    }
    return pieces;
}

/// The same as harmonicsOf(), but faster for many lines, and not the same to the last bit. A wave has harmonics only
/// because of its corners, where the level jumps or the slope changes.
Harmonics harmonicsOfCorners(const std::vector<Line>& lines)
{
    const auto slopeOf = [](const Line& line) { return (line.toLevel - line.fromLevel) / (line.toTime - line.fromTime); };
    Harmonics harmonics(WaveTable::mostHarmonics);
    const Line* before = &lines.back();
    for (const Line& line : lines) {
        const double jump = line.fromLevel - before->toLevel;
        const double bend = slopeOf(line) - slopeOf(*before);
        before = &line;
        if (jump == 0 && bend == 0)
            continue;
        const std::complex<double> turn = std::polar(1.0, 2 * pi * line.fromTime);
        std::complex<double> place = turn;
        for (std::size_t index = 0; index < harmonics.size(); ++index) {
            const double turns = 2 * pi * static_cast<double>(index + 1);
            const std::complex<double> share = std::complex<double>(jump, bend / turns) * place * (2 / turns);
            harmonics[index].sine += share.real();
            harmonics[index].cosine -= share.imag();
            place *= turn;
        }
    }
    return harmonics;
}

/// The integral of sin(pi * halfWaves * t / length) * e^(-i * turns * t), for t from 0 to `length`.
std::complex<double> overlap(double halfWaves, double length, double turns)
{
    const double own = pi * halfWaves;
    const double other = turns * length;
    const double apart = (own - other) / 2;
    const double nearness = apart == 0 ? 1 : std::sin(apart) / apart;
    return std::complex<double>(0, -length * own / (own + other) * nearness) * std::polar(1.0, apart);
}

/// In each half, a sine stays a sine, but of another pitch.
Harmonics bentSines(const Recipe& recipe, double width)
{
    Harmonics harmonics(WaveTable::mostHarmonics);
    for (std::size_t index = 0; index < harmonics.size(); ++index) {
        const double turns = 2 * pi * static_cast<double>(index + 1);
        const std::complex<double> toSecondHalf = std::polar(1.0, -turns * width);
        std::complex<double> sum = 0;
        for (std::size_t partial = 0; partial < recipe.sines.size(); ++partial) {
            const double level = recipe.sines[partial].sine;
            if (level == 0)
                continue;
            const auto halfWaves = static_cast<double>(partial + 1); // In each half of the cycle.
            sum += level * overlap(halfWaves, width, turns);
            if (!recipe.restsInSecondHalf)
                sum += (partial % 2 == 0 ? -level : level) * toSecondHalf * overlap(halfWaves, 1 - width, turns);
        }
        harmonics[index] = {-2 * sum.imag(), 2 * sum.real()};
    }
    return harmonics;
}

/// A narrow or a drawn wave can be loud up to its last harmonic. With this room that one still fades out when Tune jumps
/// by three octaves. With the usual room it would stop at once, which clicks.
constexpr double roomForLoudHarmonics = 1.2;

WaveTable bentTable(Waveform waveform, double width)
{
    const Recipe recipe = recipeOf(waveform);
    const Harmonics harmonics = recipe.lines.empty()
        ? bentSines(recipe, width)
        : harmonicsOfCorners(bentLines(recipe.lines, recipe.cyclesInLoop, width));
    return WaveTable(harmonics, roomForLoudHarmonics);
}

using Points = std::vector<std::int16_t>;

WaveTable drawnTable(const Points& points, double width)
{
    std::vector<Line> lines;
    const auto last = static_cast<double>(points.size() - 1);
    for (std::size_t point = 1; point < points.size(); ++point)
        lines.push_back({static_cast<double>(point - 1) / last, static_cast<double>(point) / last,
                         static_cast<double>(points[point - 1]), static_cast<double>(points[point])});
    return WaveTable(harmonicsOfCorners(bentLines(lines, 1, width)), roomForLoudHarmonics);
}

/// The tables of drawn waves, and those for widths other than 50%. Any thread may ask.
class TablesOnRequest {
public:
    /// The points are for a drawn wave. Any other one has none.
    std::shared_ptr<const WaveTable> tableOf(Waveform waveform, double percent, const Points& points = {})
    {
        const std::lock_guard guard(lock);
        const auto isWanted = [&](const Entry& entry) {
            return entry.waveform == waveform && entry.percent == percent && entry.points == points;
        };
        const auto found = std::ranges::find_if(entries, isWanted);
        if (found != entries.end()) {
            std::rotate(found, found + 1, entries.end());
        } else {
            const double width = percent / 100;
            entries.push_back({waveform, percent, points,
                std::make_shared<const WaveTable>(points.empty() ? bentTable(waveform, width) : drawnTable(points, width))});
        }
        return entries.back().table;
    }

    void letGoOfUnused()
    {
        const std::lock_guard guard(lock);
        const auto isUnused = [](const Entry& entry) { return entry.table.use_count() == 1; };
        auto unused = static_cast<std::size_t>(std::ranges::count_if(entries, isUnused));
        std::erase_if(entries, [&](const Entry& entry) {
            const bool goes = unused > unusedTablesKept && isUnused(entry);
            unused -= goes ? 1 : 0;
            return goes;
        });
    }

private:
    struct Entry {
        Waveform waveform;
        double percent;
        Points points;
        std::shared_ptr<const WaveTable> table;
    };
    std::mutex lock;
    std::vector<Entry> entries; ///< What was asked for last is at the end.
};

TablesOnRequest& tablesOnRequest()
{
    static TablesOnRequest tables;
    return tables;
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

bool hasWidth(Waveform waveform)
{
    switch (waveform) {
    case Waveform::hiss:
    case Waveform::clap:
        return false;
    default:
        return true;
    }
}

double bent(double phase, double width)
{
    return phase < width ? phase / (2 * width) : 0.5 + (phase - width) / (2 * (1 - width));
}

HeldSource sourceOf(Waveform waveform, double percent)
{
    TablesOnRequest& tables = tablesOnRequest();
    tables.letGoOfUnused();
    const Wave& wave = waveOf(waveform);
    if (wave.kind == Wave::Kind::pulse)
        return {pulseOf(percent)};
    if (!wave.table)
        return {{.crunchWidth = percent / 100}};
    if (percent == 50)
        return {{&*wave.table, wave.loopsPerCycle}};
    std::shared_ptr<const WaveTable> table = tables.tableOf(waveform, percent);
    const WaveSource source{table.get(), wave.loopsPerCycle};
    return {source, std::move(table)};
}

HeldSource sourceOf(const DrawnWave& wave, double percent)
{
    TablesOnRequest& tables = tablesOnRequest();
    tables.letGoOfUnused();
    std::shared_ptr<const WaveTable> table = tables.tableOf(Waveform::drawn, percent, wave.points);
    const WaveSource source{table.get()};
    return {source, std::move(table)};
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
