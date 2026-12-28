#include "PatternGradient.h"
#include "../look/Oklab.h"
#include "synth/voices/Tails.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <numbers>
#include <numeric>
#include <span>
#include <type_traits>

namespace iconsequence::patterns {

namespace {
// The gradient of the Pattern Grid has a pixel for each point of a chip of this size. All distances count on it.
constexpr int fullWidth = 132, fullHeight = 66;

// Everything to tune is here, and in slotsForFullColour and usualInstrumentStrength.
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

    // The instruments have a gradient of their own, which is made in the same way, but with less blur down. It shows in
    // the lower half of each filled slot. These halves are blurred, and then counted this many times, up to 1.
    float instrumentBlurDown = 3.0f;
    float edgeAcross = 6.5f, edgeDown = 5.0f, halfGain = 1.5f;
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

std::vector<FilledSlot> filledSlotsOf(const ColouredPattern& pattern, juce::Colour NoteColours::* which)
{
    std::vector<FilledSlot> slots;
    for (size_t track = 0; track < pattern.size(); ++track)
        for (size_t step = 0; step < pattern[track].size(); ++step)
            if (const auto& colours = pattern[track][step]) {
                const auto [lightness, a, b] = look::oklabOf((*colours).*which);
                slots.push_back({track, step, static_cast<float>(lightness), static_cast<float>(a),
                                 static_cast<float>(b), static_cast<float>(std::hypot(a, b))});
            }
    return slots;
}

// Along one side of the chip, a number for each slot and each point.
template <int slots, int points>
using Side = std::array<Numbers<points>, static_cast<size_t>(slots)>;

// From the place of the slot, counted in slots, and that of the point as a share of the side.
template <int slots, int points>
Side<slots, points> sideWith(const std::function<float(float, float)>& numberFor)
{
    Side<slots, points> side;
    for (size_t slot = 0; slot < side.size(); ++slot)
        for (size_t point = 0; point < side[slot].size(); ++point)
            side[slot][point] =
                numberFor(static_cast<float>(slot), (static_cast<float>(point) + 0.5f) / static_cast<float>(points));
    return side;
}

// How far each point is from this place in each slot, squared. The place is 0 where the slot begins, and 1 at its end.
template <int slots, int points>
Side<slots, points> distancesFrom(float place)
{
    return sideWith<slots, points>([place](float slot, float point) {
        return squared((point - (slot + place) / static_cast<float>(slots)) * static_cast<float>(points));
    });
}

// How much of the glow of each slot is left at each point.
template <int slots, int points>
Side<slots, points> glowWith(float reach)
{
    return sideWith<slots, points>([reach](float slot, float point) {
        return std::exp(-0.5f * squared((point - (slot + 0.5f) / static_cast<float>(slots)) / reach));
    });
}

// 1 in each slot from this place on, and 0 elsewhere, with blurred edges. At the edges of the chip it goes on.
template <int slots, int points>
Side<slots, points> filledFrom(float place, float softness)
{
    return sideWith<slots, points>([=](float slot, float point) {
        const auto shareBefore = [&](float edge) {
            if (edge <= 0 || edge >= static_cast<float>(slots))
                return edge <= 0 ? 0.0f : 1.0f;
            const auto after = point - edge / static_cast<float>(slots);
            return std::erfc(after / (softness * std::numbers::sqrt2_v<float>)) / 2;
        };
        return shareBefore(slot + 1) - shareBefore(slot + place);
    });
}

// For each of so many points along a side, the last one of so many others that comes before it, and how far it is on
// the way to the next one. Before the first and after the last there is none, so it stays there.
struct Neighbour {
    size_t before;
    float share;
};
template <int points, int others>
std::array<Neighbour, static_cast<size_t>(points)> neighboursOf()
{
    std::array<Neighbour, static_cast<size_t>(points)> all;
    for (size_t point = 0; point < all.size(); ++point) {
        const auto place = (static_cast<float>(point) + 0.5f) * static_cast<float>(others) / static_cast<float>(points);
        const auto way = std::clamp(place - 0.5f, 0.0f, static_cast<float>(others - 1));
        const auto before = std::floor(way);
        all[point] = {static_cast<size_t>(before), way - before};
    }
    return all;
}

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
    static constexpr int pointsAcross = width, pointsDown = height;

    using Line = Numbers<width>;

    struct Row {
        Line lightness{}, a{}, b{}; // OKLab
    };
    static constexpr std::array channels{&Row::lightness, &Row::a, &Row::b};

    using Across = Side<stepCount, width>;
    using Down = Side<tracksInPattern, height>;

    // The same for every pattern.
    struct Tables {
        Across distanceAcross = distancesFrom<stepCount, width>(0.5f);
        Down distanceOfNotes = distancesFrom<tracksInPattern, height>(0.5f);
        Down distanceOfInstruments = distancesFrom<tracksInPattern, height>(0.75f); // The middle of the lower half
        Across glowAcross = glowWith<stepCount, width>(rule.glowAcross);
        Down glowDown = glowWith<tracksInPattern, height>(rule.glowDown);
        Across slotsAcross = filledFrom<stepCount, width>(0, rule.edgeAcross / fullWidth);
        Down lowerHalves = filledFrom<tracksInPattern, height>(0.5f, rule.edgeDown / fullHeight);
    };

    static const Tables& tables()
    {
        static const Tables ready;
        return ready;
    }

    // One row of points: first the sums over all filled slots, then their average.
    struct Sums {
        Line weight{}, lightness{}, a{}, b{}, chroma{};

        template <size_t count>
        void add(size_t y, std::span<const FilledSlot, count> slots, const Down& distanceDown)
        {
            std::array<const float*, count> distancesAcross;
            std::array<float, count> distances;
            for (size_t i = 0; i < count; ++i) {
                distancesAcross[i] = tables().distanceAcross[slots[i].step].data();
                distances[i] = distanceDown[slots[i].track][y] + squared(rule.softness * scale);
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

    static Row averageOf(std::span<const FilledSlot> slots, const Down& distanceDown, size_t y)
    {
        constexpr size_t atOnce = 4; // Much faster than one by one, because the sums are read and written less often.
        Sums sums;
        for (; slots.size() >= atOnce; slots = slots.subspan(atOnce))
            sums.add(y, slots.first<atOnce>(), distanceDown);
        for (; !slots.empty(); slots = slots.subspan(1))
            sums.add(y, slots.first<1>(), distanceDown);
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

    // For each point, the sum of what the filled slots have there: the number across times the one down.
    class SumOfSlots {
    public:
        SumOfSlots(std::span<const FilledSlot> slots, const Across& across, const Down& numbersDown) : down(numbersDown)
        {
            for (const auto& slot : slots)
                for (size_t x = 0; x < width; ++x)
                    ofTrack[slot.track][x] += across[slot.step][x];
        }

        Line at(size_t y) const
        {
            Line sum{};
            for (size_t track = 0; track < ofTrack.size(); ++track)
                for (size_t x = 0; x < width; ++x)
                    sum[x] += down[track][y] * ofTrack[track][x];
            return sum;
        }

    private:
        const Down& down;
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
    static constexpr int reachOf(float softness) { return static_cast<int>(3.5f * softness * scale) + 1; }

    template <int reach>
    class Weights {
    public:
        explicit Weights(float softness)
        {
            for (size_t i = 0; i < weights.size(); ++i)
                weights[i] = std::exp(-0.5f * squared(static_cast<float>(i) / (softness * scale)));
            weights[0] /= 2; // It counts for both sides.
            const auto all = 2 * std::accumulate(weights.begin(), weights.end(), 0.0f);
            for (auto& weight : weights)
                weight /= all;
        }

        void add(Line& sum, int away, const float* one, const float* other) const
        {
            const auto weight = weights[static_cast<size_t>(away)];
            for (size_t x = 0; x < width; ++x)
                sum[x] += weight * (one[x] + other[x]);
        }

    private:
        Numbers<reach + 1> weights;
    };

    // Past the edges, the colours of the edge go on.
    template <int reachDown>
    static Row blurredAt(int y, const std::vector<Row>& rows, const Weights<reachDown>& down)
    {
        constexpr int reach = reachOf(rule.blur);
        static const Weights<reach> across{rule.blur};
        Row upAndDown, result;
        for (int away = 0; away <= reachDown; ++away) {
            const auto& above = rows[static_cast<size_t>(std::max(y - away, 0))];
            const auto& below = rows[static_cast<size_t>(std::min(y + away, height - 1))];
            for (const auto channel : channels)
                down.add(upAndDown.*channel, away, (above.*channel).data(), (below.*channel).data());
        }
        for (const auto channel : channels) {
            Numbers<reach + width + reach> line;
            const auto first = line.begin() + reach, last = std::ranges::copy(upAndDown.*channel, first).out;
            std::fill(line.begin(), first, *first);
            std::fill(last, line.end(), *(last - 1));
            for (int away = 0; away <= reach; ++away)
                across.add(result.*channel, away, line.data() + reach - away, line.data() + reach + away);
        }
        return result;
    }

    // The colours between the filled slots, before the blur.
    static std::vector<Row> blend(std::span<const FilledSlot> slots, const Down& distanceDown)
    {
        const auto brightness = brightnessWith(static_cast<int>(slots.size()));
        const SumOfSlots glow{slots, tables().glowAcross, tables().glowDown};
        std::vector<Row> rows;
        rows.reserve(height);
        for (size_t y = 0; y < height; ++y) {
            auto& row = rows.emplace_back(averageOf(slots, distanceDown, y));
            keepOnScreen(row);
            if (brightness < 1)
                darken(row, glow.at(y), brightness);
        }
        return rows;
    }

    // The finished gradient of the instruments alone.
    static std::vector<Row> blendOfInstruments(std::span<const FilledSlot> slots)
    {
        static const Weights<reachOf(rule.instrumentBlurDown)> down{rule.instrumentBlurDown};
        const auto blended = blend(slots, tables().distanceOfInstruments);
        std::vector<Row> rows;
        rows.reserve(height);
        for (int y = 0; y < height; ++y)
            rows.push_back(blurredAt(y, blended, down));
        return rows;
    }

    // A row from a gradient with other points, which are blended.
    template <typename Other>
    static Row stretched(const std::vector<typename Other::Row>& rows, int y)
    {
        if constexpr (std::is_same_v<Other, Points>) {
            return rows[static_cast<size_t>(y)];
        } else {
            static const auto across = neighboursOf<width, Other::pointsAcross>();
            static const auto down = neighboursOf<height, Other::pointsDown>();
            const auto& [above, share] = down[static_cast<size_t>(y)];
            const auto &first = rows[above], &second = rows[std::min(above + 1, rows.size() - 1)];
            Row row;
            for (size_t channel = 0; channel < channels.size(); ++channel) {
                const auto &upper = first.*Other::channels[channel], &lower = second.*Other::channels[channel];
                typename Other::Line line;
                for (size_t x = 0; x < line.size(); ++x)
                    line[x] = upper[x] + share * (lower[x] - upper[x]);
                for (size_t x = 0; x < width; ++x) {
                    const auto& [left, way] = across[x];
                    const auto right = std::min(left + 1, line.size() - 1);
                    (row.*channels[channel])[x] = line[left] + way * (line[right] - line[left]);
                }
            }
            return row;
        }
    }

    // The gradient of the instruments is blurred more than a point is wide, so a large one needs only half the points.
    // That takes a quarter of the time.
    static constexpr int pointsForOne = scale < 1 ? 1 : 2;
    using ForInstruments = Points<width / pointsForOne, height / pointsForOne>;

    static juce::Image gradientOf(const ColouredPattern& pattern, const juce::ImageType& type, float strength)
    {
        const auto slots = filledSlotsOf(pattern, &NoteColours::note);
        if (slots.empty())
            return {};
        const auto notes = blend(slots, tables().distanceOfNotes);
        const auto instruments = ForInstruments::blendOfInstruments(filledSlotsOf(pattern, &NoteColours::instrument));
        const SumOfSlots lowerHalves{slots, tables().slotsAcross, tables().lowerHalves};

        const auto rowAt = [&](int y) {
            static const Weights<reachOf(rule.blur)> down{rule.blur};
            auto row = blurredAt(y, notes, down);
            const auto other = stretched<ForInstruments>(instruments, y);
            const auto filled = lowerHalves.at(static_cast<size_t>(y));
            for (const auto channel : channels)
                for (size_t x = 0; x < width; ++x) {
                    auto& shown = (row.*channel)[x];
                    shown += strength * std::min(1.0f, rule.halfGain * filled[x]) * ((other.*channel)[x] - shown);
                }
            return row;
        };
        const auto& screen = theScreen();
        juce::Image picture{juce::Image::ARGB, width + 2 * border, height + 2 * border, false, type};
        juce::Image::BitmapData pixels{picture, juce::Image::BitmapData::writeOnly};
        for (int y = 0; y < pixels.height; ++y) {
            const auto row = rowAt(std::clamp(y - border, 0, height - 1));
            for (int x = 0; x < pixels.width; ++x) {
                const auto point = static_cast<size_t>(std::clamp(x - border, 0, width - 1));
                pixels.setPixelColour(x, y, screen.show(lightAt(row, point)));
            }
        }
        return picture;
    }
};
} // namespace

SongSounds::SongSounds(const Song& song)
    : tempo(song.tempo),
      shuffle(song.shuffle),
      instruments(song.instruments.begin(), song.instruments.end()),
      arps(look::instrumentArps(song))
{
    for (const auto& instrument : song.instruments)
        ownColours.push_back(instrument.colour);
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
        if (sound.chosenAmount(Control::arpeggioSpeed) != otherSound.chosenAmount(Control::arpeggioSpeed))
            return false; // Arp notes use it, also with Arp off.
        for (size_t index = 0; index < mostOscillators; ++index)
            if (!areSame(sound.oscillator(index), otherSound.oscillator(index)))
                return false;
        return true;
    };
    return one.tempo == other.tempo && one.shuffle == other.shuffle && one.ownColours == other.ownColours &&
           one.arps == other.arps && std::ranges::equal(one.instruments, other.instruments, haveSameTimes);
}

namespace {
juce::Colour colourOf(InstrumentNumber number, const SongSounds& sounds, const look::Palette& palette)
{
    const auto index = static_cast<size_t>(number.value() - InstrumentNumber::lowest);
    if (index >= sounds.ownColours.size() || !sounds.ownColours[index])
        return palette.instrumentColour(number.value());
    const auto [red, green, blue] = *sounds.ownColours[index];
    return {red, green, blue};
}
} // namespace

ColouredPattern colouredPattern(const Pattern& pattern, const SongSounds& sounds, const look::Palette& palette)
{
    ColouredPattern coloured;
    const auto ends = endSteps(pattern.slots);
    for (size_t track = 0; track < coloured.size(); ++track) {
        const auto& slots = pattern.slots[track];
        const auto filled = filledSlotsOn(slots, ends, sounds.instruments, sounds.tempo, sounds.shuffle);
        for (size_t step = 0; step < filled.size(); ++step)
            if (const auto noteStep = filled[step]) {
                const auto& note = std::get<Note>(slots[static_cast<size_t>(*noteStep)]);
                const auto instrument = colourOf(note.instrument, sounds, palette);
                coloured[track][step] = {palette.noteFill(note.pitch, instrument), instrument};
            }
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

juce::Image gradientOf(const ColouredPattern& pattern, const juce::ImageType& type, Fineness fineness,
                       float instrumentStrength)
{
    switch (fineness) {
    case Fineness::small:
        return Points<24, 12>::gradientOf(pattern, type, instrumentStrength);
    case Fineness::tiny:
        return Points<12, 6>::gradientOf(pattern, type, instrumentStrength);
    case Fineness::full:
        break;
    }
    return Points<fullWidth, fullHeight>::gradientOf(pattern, type, instrumentStrength);
}

juce::FillType fillWith(const juce::Image& gradient, juce::Rectangle<float> chip)
{
    const auto inside = gradient.getBounds().reduced(border).toFloat();
    return {gradient, juce::RectanglePlacement{juce::RectanglePlacement::stretchToFit}.getTransformToFit(inside, chip)};
}

} // namespace iconsequence::patterns
