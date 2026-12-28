#include "PatternGradient.h"
#include "../look/Oklab.h"
#include "synth/voices/Tails.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <numeric>
#include <span>

namespace iconsequence::patterns {

namespace {
// The gradient of the Pattern Grid has a pixel for each point of a chip of this size. All distances count on it.
constexpr int fullWidth = 132, fullHeight = 66;

// Everything to tune is here, and in slotsForFullColour.
struct Rule {
    // Each point has the average colour of all filled slots. One at distance d counts 1 / (d^2 + softness^2)^2.
    float softness = 3.5f;
    // The average of opposite hues is nearly grey. So it becomes as saturated as the notes are on average, but at most
    // this many times as much as it was.
    float mostGain = 3.0f;

    // With few notes, that colour goes towards a dark one of the same hue. The dark one has less chroma when that of
    // the colour is below nearlyGrey.
    float leastBrightness = 0.2f, brightnessCurve = 0.7f;
    float darkLightness = 0.18f, darkChroma = 0.10f, nearlyGrey = 0.04f; // OKLab

    // Around the filled slots it goes less far. How far around is a share of the chip.
    float mostGlow = 0.30f, glowSoftness = 0.75f;
    float glowAcross = 0.26f, glowDown = 0.34f;

    // Over all of it in the end, so that nobody can count the notes.
    float blur = 6.5f;
};
constexpr Rule rule{};

// A picture that fills a shape starts again where it ends, so its last pixels mix with those of the other side. One
// more pixel all around keeps that out of the chip.
constexpr int border = 1;

float squared(float value) { return value * value; }

template <int count> using Numbers = std::array<float, static_cast<size_t>(count)>;

struct FilledSlot {
    size_t track, step;
    float lightness, a, b, chroma;
};

std::vector<FilledSlot> filledSlotsOf(const ColouredPattern& pattern)
{
    std::vector<FilledSlot> slots;
    for (size_t track = 0; track < pattern.size(); ++track)
        for (size_t step = 0; step < pattern[track].size(); ++step)
            if (const auto& fill = pattern[track][step]) {
                const auto [lightness, a, b] = look::oklabOf(*fill);
                slots.push_back({track, step, static_cast<float>(lightness), static_cast<float>(a),
                                 static_cast<float>(b), static_cast<float>(std::hypot(a, b))});
            }
    return slots;
}

// For each point along one side of the chip and the middle of each slot: how far apart they are, and how much of the
// glow of the slot is left there.
template <int slots, int points> struct Side {
    explicit Side(float glowReach)
    {
        const auto middleOf = [](size_t index, int count) {
            return (static_cast<float>(index) + 0.5f) / static_cast<float>(count);
        };
        for (size_t slot = 0; slot < squaredDistance.size(); ++slot)
            for (size_t point = 0; point < squaredDistance[slot].size(); ++point) {
                const auto apart = middleOf(point, points) - middleOf(slot, slots);
                squaredDistance[slot][point] = squared(apart * static_cast<float>(points));
                glow[slot][point] = std::exp(-0.5f * squared(apart / glowReach));
            }
    }

    std::array<Numbers<points>, static_cast<size_t>(slots)> squaredDistance, glow;
};

// The chroma of the dark colour of each hue: that of the rule, or as much of it as the screen can show.
class DarkChromas {
public:
    DarkChromas()
    {
        for (size_t i = 0; i < chromas.size(); ++i) {
            const auto hue = static_cast<double>(i) / perRadian;
            double shown = 0, tooStrong = rule.darkChroma;
            if (canShow(hue, tooStrong))
                shown = tooStrong;
            for (int halvings = 0; halvings < 16; ++halvings) {
                const auto between = (shown + tooStrong) / 2;
                (canShow(hue, between) ? shown : tooStrong) = between;
            }
            chromas[i] = static_cast<float>(shown);
        }
    }

    float of(float a, float b) const
    {
        const auto hue = std::atan2(b, a); // From -pi to pi
        const auto turned = hue < 0 ? hue + 2 * std::numbers::pi_v<float> : hue;
        return chromas[static_cast<size_t>(turned * static_cast<float>(perRadian)) % chromas.size()];
    }

private:
    static constexpr size_t hues = 2048;
    static constexpr double perRadian = static_cast<double>(hues) / (2 * std::numbers::pi);

    static bool canShow(double hue, double chroma)
    {
        const auto light = look::lightOf(
            look::Oklab{.lightness = rule.darkLightness, .a = chroma * std::cos(hue), .b = chroma * std::sin(hue)});
        constexpr double unseen = 0.0001; // Too little to change a pixel.
        return std::ranges::all_of(light, [](double share) { return share >= -unseen && share <= 1 + unseen; });
    }

    std::array<float, hues> chromas;
};

const DarkChromas& darkChromas()
{
    static const DarkChromas chromas;
    return chromas;
}

// Shows light as look::onScreen() does, but its curve comes from a table, because a picture has thousands of pixels.
class Screen {
public:
    Screen()
    {
        for (size_t i = 0; i < channelFor.size(); ++i)
            channelFor[i] = look::onScreen({static_cast<double>(i) / finest, 0, 0}).getRed();
    }

    juce::Colour show(const look::Light& light) const
    {
        return {channel(light[0]), channel(light[1]), channel(light[2])};
    }

private:
    static constexpr int finest = 16384; // So that one step is a fifth of one in the darkest colours.

    juce::uint8 channel(double share) const
    {
        return channelFor[static_cast<size_t>(std::clamp(share, 0.0, 1.0) * finest + 0.5)];
    }

    std::array<juce::uint8, finest + 1> channelFor;
};

const Screen& theScreen()
{
    static const Screen screen;
    return screen;
}

// A gradient of this many points.
template <int width, int height> struct Points {
    static constexpr float scale = static_cast<float>(width) / fullWidth; // Of the usual ones

    using Line = Numbers<width>;

    struct Row {
        Line lightness{}, a{}, b{}; // OKLab
    };
    static constexpr std::array channels{&Row::lightness, &Row::a, &Row::b};

    static const auto& across()
    {
        static const Side<stepCount, width> side{rule.glowAcross};
        return side;
    }

    static const auto& down()
    {
        static const Side<tracksInPattern, height> side{rule.glowDown};
        return side;
    }

    // One row of points: first the sums over all filled slots, then their average.
    struct Sums {
        Line weight{}, lightness{}, a{}, b{}, chroma{};

        template <size_t count> void add(size_t y, std::span<const FilledSlot, count> slots)
        {
            std::array<const float*, count> distancesAcross;
            std::array<float, count> distances;
            for (size_t i = 0; i < count; ++i) {
                distancesAcross[i] = across().squaredDistance[slots[i].step].data();
                distances[i] = down().squaredDistance[slots[i].track][y] + squared(rule.softness * scale);
            }
            for (size_t x = 0; x < width; ++x) {
                struct {
                    float weight, lightness, a, b, chroma;
                } sum{weight[x], lightness[x], a[x], b[x], chroma[x]};
                for (size_t i = 0; i < count; ++i) {
                    const auto own = squared(1.0f / (distancesAcross[i][x] + distances[i]));
                    sum.weight += own;
                    sum.lightness += own * slots[i].lightness;
                    sum.a += own * slots[i].a;
                    sum.b += own * slots[i].b;
                    sum.chroma += own * slots[i].chroma;
                }
                weight[x] = sum.weight;
                lightness[x] = sum.lightness;
                a[x] = sum.a;
                b[x] = sum.b;
                chroma[x] = sum.chroma;
            }
        }

        Row average() const
        {
            Row row;
            for (size_t x = 0; x < width; ++x) {
                const auto left = std::sqrt(a[x] * a[x] + b[x] * b[x]); // Of the chroma, after opposite hues met.
                const auto gain = chroma[x] < rule.mostGain * left ? chroma[x] / left : rule.mostGain;
                row.lightness[x] = lightness[x] / weight[x];
                row.a[x] = a[x] * gain / weight[x];
                row.b[x] = b[x] * gain / weight[x];
            }
            return row;
        }
    };

    static Row averageOf(std::span<const FilledSlot> slots, size_t y)
    {
        constexpr size_t atOnce = 4; // Much faster than one by one, because the sums are read and written less often.
        Sums sums;
        for (; slots.size() >= atOnce; slots = slots.subspan(atOnce))
            sums.add(y, slots.first<atOnce>());
        for (; !slots.empty(); slots = slots.subspan(1))
            sums.add(y, slots.first<1>());
        return sums.average();
    }

    static look::Light lightAt(const Row& row, size_t x)
    {
        return look::lightOf(look::Oklab{.lightness = row.lightness[x], .a = row.a[x], .b = row.b[x]});
    }

    // Some averages are stronger than any colour on the screen. The blur must begin with what the screen shows of them.
    static void keepOnScreen(Row& row)
    {
        for (size_t x = 0; x < width; ++x) {
            auto light = lightAt(row, x);
            if (std::ranges::all_of(light, [](double share) { return share >= 0 && share <= 1; }))
                continue;
            for (auto& share : light)
                share = std::clamp(share, 0.0, 1.0);
            const auto [lightness, a, b] = look::oklabOf(light);
            row.lightness[x] = static_cast<float>(lightness);
            row.a[x] = static_cast<float>(a);
            row.b[x] = static_cast<float>(b);
        }
    }

    // Around the filled slots, for each point: more where more of them are near.
    class Glow {
    public:
        explicit Glow(std::span<const FilledSlot> slots)
        {
            for (const auto& slot : slots)
                for (size_t x = 0; x < width; ++x)
                    ofTrack[slot.track][x] += across().glow[slot.step][x];
        }

        Line at(size_t y) const
        {
            Line glow{};
            for (size_t track = 0; track < ofTrack.size(); ++track)
                for (size_t x = 0; x < width; ++x)
                    glow[x] += down().glow[track][y] * ofTrack[track][x];
            return glow;
        }

    private:
        std::array<Line, static_cast<size_t>(tracksInPattern)> ofTrack{};
    };

    static void darken(Row& row, const Line& glow, float brightness)
    {
        const auto& chromas = darkChromas();
        for (size_t x = 0; x < width; ++x) {
            const auto chroma = std::sqrt(row.a[x] * row.a[x] + row.b[x] * row.b[x]);
            const auto wanted = rule.darkChroma * std::min(1.0f, chroma / rule.nearlyGrey);
            const auto dark = std::min(wanted, chromas.of(row.a[x], row.b[x])) / std::max(chroma, 0.000001f);
            const auto glowing = rule.mostGlow * glow[x] / (glow[x] + rule.glowSoftness);
            const auto bright = brightness + (1 - brightness) * glowing;
            row.lightness[x] = rule.darkLightness + bright * (row.lightness[x] - rule.darkLightness);
            row.a[x] *= dark + bright * (1 - dark);
            row.b[x] *= dark + bright * (1 - dark);
        }
    }

    // A Gaussian. What lies further away than its reach would count less than 1/400 of what lies in the middle.
    class Blur {
    public:
        Blur()
        {
            for (size_t i = 0; i < weights.size(); ++i)
                weights[i] = std::exp(-0.5f * squared(static_cast<float>(i) / (rule.blur * scale)));
            weights[0] /= 2; // It counts for both sides.
            const auto all = 2 * std::accumulate(weights.begin(), weights.end(), 0.0f);
            for (auto& weight : weights)
                weight /= all;
        }

        // Past the edges, the colours of the edge go on.
        Row at(int y, const std::vector<Row>& rows) const
        {
            Row upAndDown, result;
            for (int away = 0; away <= reach; ++away) {
                const auto& above = rows[static_cast<size_t>(std::max(y - away, 0))];
                const auto& below = rows[static_cast<size_t>(std::min(y + away, height - 1))];
                for (const auto channel : channels)
                    add(upAndDown.*channel, away, (above.*channel).data(), (below.*channel).data());
            }
            for (const auto channel : channels) {
                Numbers<reach + width + reach> line;
                const auto first = line.begin() + reach, last = std::ranges::copy(upAndDown.*channel, first).out;
                std::fill(line.begin(), first, *first);
                std::fill(last, line.end(), *(last - 1));
                for (int away = 0; away <= reach; ++away)
                    add(result.*channel, away, line.data() + reach - away, line.data() + reach + away);
            }
            return result;
        }

    private:
        static constexpr int reach = static_cast<int>(3.5f * rule.blur * scale) + 1;

        void add(Line& sum, int away, const float* one, const float* other) const
        {
            const auto weight = weights[static_cast<size_t>(away)];
            for (size_t x = 0; x < width; ++x)
                sum[x] += weight * (one[x] + other[x]);
        }

        Numbers<reach + 1> weights;
    };

    static juce::Image pictureOf(const std::vector<Row>& rows, const juce::ImageType& type)
    {
        static const Blur blur;
        const auto& screen = theScreen();
        juce::Image picture{juce::Image::ARGB, width + 2 * border, height + 2 * border, false, type};
        juce::Image::BitmapData pixels{picture, juce::Image::BitmapData::writeOnly};
        for (int y = 0; y < pixels.height; ++y) {
            const auto row = blur.at(std::clamp(y - border, 0, height - 1), rows);
            for (int x = 0; x < pixels.width; ++x) {
                const auto point = static_cast<size_t>(std::clamp(x - border, 0, width - 1));
                pixels.setPixelColour(x, y, screen.show(lightAt(row, point)));
            }
        }
        return picture;
    }

    static juce::Image gradientOf(const ColouredPattern& pattern, const juce::ImageType& type)
    {
        const auto slots = filledSlotsOf(pattern);
        if (slots.empty())
            return {};

        const auto brightness = brightnessWith(static_cast<int>(slots.size()));
        const Glow glow{slots};
        std::vector<Row> rows;
        for (size_t y = 0; y < height; ++y) {
            auto& row = rows.emplace_back(averageOf(slots, y));
            keepOnScreen(row);
            if (brightness < 1)
                darken(row, glow.at(y), brightness);
        }
        return pictureOf(rows, type);
    }
};
} // namespace

SongSounds::SongSounds(const Song& song)
    : tempo(song.tempo),
      shuffle(song.shuffle),
      instruments(song.instruments.begin(), song.instruments.end()),
      arps(look::instrumentArps(song))
{
}

bool patternsLookAlike(const SongSounds& one, const SongSounds& other)
{
    constexpr std::array controls{Control::attack,     Control::decay,    Control::sustain,    Control::release,
                                  Control::lengthSync, Control::lengthMs, Control::lengthSteps};
    const auto areSame = [&](const OscillatorSound* sound, const OscillatorSound* otherSound) {
        if (sound == nullptr || otherSound == nullptr)
            return sound == otherSound;
        return std::ranges::all_of(controls,
                                   [&](Control control) { return (*sound)[control] == (*otherSound)[control]; });
    };
    const auto haveSameTimes = [&](const InstrumentSound& sound, const InstrumentSound& otherSound) {
        for (size_t index = 0; index < mostOscillators; ++index)
            if (!areSame(sound.oscillator(index), otherSound.oscillator(index)))
                return false;
        return true;
    };
    return one.tempo == other.tempo && one.shuffle == other.shuffle && one.arps == other.arps &&
           std::ranges::equal(one.instruments, other.instruments, haveSameTimes);
}

ColouredPattern colouredPattern(const Pattern& pattern, const SongSounds& sounds)
{
    ColouredPattern coloured;
    const auto ends = endSteps(pattern.slots);
    for (size_t track = 0; track < coloured.size(); ++track) {
        const auto& slots = pattern.slots[track];
        const auto filled = filledSlotsOn(slots, ends, sounds.instruments, sounds.tempo, sounds.shuffle);
        for (size_t step = 0; step < filled.size(); ++step)
            if (const auto noteStep = filled[step])
                coloured[track][step] = look::noteFill(std::get<Note>(slots[static_cast<size_t>(*noteStep)]).pitch);
    }
    return coloured;
}

int filledSlots(const ColouredPattern& pattern)
{
    std::ptrdiff_t filled = 0;
    for (const auto& track : pattern)
        filled += std::ranges::count_if(track, [](const auto& fill) { return fill.has_value(); });
    return static_cast<int>(filled);
}

float brightnessWith(int filled)
{
    const auto way = static_cast<float>(filled - 1) / static_cast<float>(slotsForFullColour - 1);
    return rule.leastBrightness +
           (1 - rule.leastBrightness) * std::pow(std::clamp(way, 0.0f, 1.0f), rule.brightnessCurve);
}

juce::Image gradientOf(const ColouredPattern& pattern, const juce::ImageType& type, Fineness fineness)
{
    switch (fineness) {
    case Fineness::small:
        return Points<24, 12>::gradientOf(pattern, type);
    case Fineness::tiny:
        return Points<12, 6>::gradientOf(pattern, type);
    case Fineness::full:
        break;
    }
    return Points<fullWidth, fullHeight>::gradientOf(pattern, type);
}

juce::FillType fillWith(const juce::Image& gradient, juce::Rectangle<float> chip)
{
    const auto inside = gradient.getBounds().reduced(border).toFloat();
    return {gradient, juce::RectanglePlacement{juce::RectanglePlacement::stretchToFit}.getTransformToFit(inside, chip)};
}

} // namespace iconsequence::patterns
