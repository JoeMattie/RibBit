#include "PatternGradient.h"
#include "../grid/StopLines.h"
#include "../look/Oklab.h"

#include <cmath>
#include <span>

namespace iconsequence::patterns {

namespace {
// Everything to tune is here. Every note is a point of colour in the middle of its slot, and every point of the picture
// is the average of all notes. A note at distance d counts 1 / (d^2 + softness^2)^2.
struct Rule {
    double width = 132.0, height = 66.0; // Of the chip on which the distances count.
    double softness = 3.5;
    // The average of opposite hues is nearly grey. So it becomes as saturated as the notes are on average, but at most
    // this many times as much as it was.
    float mostGain = 3.0f;
};
constexpr Rule rule{};

// On a chip of 66 x 32 pixels, as on a sharp screen, a picture with more pixels looks the same.
constexpr int pixelsInStep = 2, pixelsInTrack = 8;

// A picture that fills a shape starts again where it ends, so its last pixels mix with those of the other side. One
// more pixel all around keeps that out of the chip.
constexpr int border = 1;

constexpr int width = stepCount * pixelsInStep + 2 * border;
constexpr int height = tracksInPattern * pixelsInTrack + 2 * border;

// How much a note counts, for each number of pixels from its slot to where it is looked at.
class Weights {
public:
    Weights()
    {
        // The middle of a slot lies between two pixels.
        const auto distance = [](int pixels, double unitsInPixel) { return (pixels + 0.5) * unitsInPixel; };
        for (int down = -height; down < height; ++down)
            for (int right = -width; right < width; ++right) {
                const auto x = distance(right, rule.width / (stepCount * pixelsInStep));
                const auto y = distance(down, rule.height / (tracksInPattern * pixelsInTrack));
                const auto nearness = 1 / (x * x + y * y + rule.softness * rule.softness);
                rows[static_cast<size_t>(down + height)][static_cast<size_t>(right + width)] =
                    static_cast<float>(nearness * nearness);
            }
    }

    // For the pixels of row y from the left edge on.
    const float* alongRow(int y, SlotPosition note) const
    {
        const int down = y - border - note.track * pixelsInTrack - pixelsInTrack / 2;
        const int right = -border - note.step * pixelsInStep - pixelsInStep / 2;
        return &rows[static_cast<size_t>(down + height)][static_cast<size_t>(right + width)];
    }

private:
    std::array<std::array<float, 2 * width>, 2 * height> rows;
};

struct Point {
    SlotPosition place;
    float lightness, a, b, chroma; // OKLab
};

std::vector<Point> pointsOf(const ColouredPattern& pattern)
{
    std::vector<Point> points;
    for (int track = 0; track < tracksInPattern; ++track)
        for (int step = 0; step < stepCount; ++step)
            if (const auto& fill = pattern[static_cast<size_t>(track)][static_cast<size_t>(step)]) {
                const auto [lightness, a, b] = look::oklabOf(*fill);
                points.push_back({{track, step},
                                  static_cast<float>(lightness),
                                  static_cast<float>(a),
                                  static_cast<float>(b),
                                  static_cast<float>(std::hypot(a, b))});
            }
    return points;
}

// One row of pixels: first the sums over all notes, then their average.
struct Row {
    std::array<float, width> weight{}, lightness{}, a{}, b{}, chroma{};

    template <size_t count> void add(const Weights& weights, int y, std::span<const Point, count> points)
    {
        std::array<const float*, count> weightsOf;
        for (size_t i = 0; i < count; ++i)
            weightsOf[i] = weights.alongRow(y, points[i].place);
        for (size_t x = 0; x < width; ++x) {
            struct {
                float weight, lightness, a, b, chroma;
            } sum{weight[x], lightness[x], a[x], b[x], chroma[x]};
            for (size_t i = 0; i < count; ++i) {
                const auto own = weightsOf[i][x];
                sum.weight += own;
                sum.lightness += own * points[i].lightness;
                sum.a += own * points[i].a;
                sum.b += own * points[i].b;
                sum.chroma += own * points[i].chroma;
            }
            weight[x] = sum.weight;
            lightness[x] = sum.lightness;
            a[x] = sum.a;
            b[x] = sum.b;
            chroma[x] = sum.chroma;
        }
    }

    void takeAverage()
    {
        for (size_t x = 0; x < width; ++x) {
            const auto left = std::sqrt(a[x] * a[x] + b[x] * b[x]); // Of the chroma, after opposite hues met.
            const auto gain = chroma[x] < rule.mostGain * left ? chroma[x] / left : rule.mostGain;
            lightness[x] /= weight[x];
            a[x] *= gain / weight[x];
            b[x] *= gain / weight[x];
        }
    }

    juce::Colour colourAt(size_t x) const
    {
        return look::onScreen(look::lightOf(look::Oklab{.lightness = lightness[x], .a = a[x], .b = b[x]}));
    }
};

Row averageOf(const std::vector<Point>& points, const Weights& weights, int y)
{
    constexpr size_t atOnce = 4; // Much faster than one by one, because the sums are read and written less often.
    Row row;
    std::span<const Point> rest{points};
    for (; rest.size() >= atOnce; rest = rest.subspan(atOnce))
        row.add(weights, y, rest.first<atOnce>());
    for (; !rest.empty(); rest = rest.subspan(1))
        row.add(weights, y, rest.first<1>());
    row.takeAverage();
    return row;
}
} // namespace

ColouredPattern colouredPattern(const Pattern& pattern)
{
    ColouredPattern coloured;
    const auto fill = [&coloured](SlotPosition from, SlotPosition to, Pitch pitch) {
        for (int step = from.step; step <= to.step; ++step)
            coloured[static_cast<size_t>(from.track)][static_cast<size_t>(step)] = look::noteFill(pitch);
    };

    for (int track = 0; track < tracksInPattern; ++track)
        for (int step = 0; step < stepCount; ++step)
            if (const auto* note = std::get_if<Note>(&pattern.at({track, step})))
                fill({track, step}, {track, step}, note->pitch);

    SlotGrid alone;
    alone.setRow(0, pattern);
    for (const auto& line : grid::stopLines(alone))
        fill(line.from, line.to, line.pitch);
    return coloured;
}

juce::Image gradientOf(const ColouredPattern& pattern)
{
    const auto points = pointsOf(pattern);
    if (points.empty())
        return {};

    static const Weights weights;
    juce::Image picture{juce::Image::ARGB, width, height, false};
    juce::Image::BitmapData pixels{picture, juce::Image::BitmapData::writeOnly};
    for (int y = 0; y < height; ++y) {
        const auto row = averageOf(points, weights, y);
        for (int x = 0; x < width; ++x)
            pixels.setPixelColour(x, y, row.colourAt(static_cast<size_t>(x)));
    }
    return picture;
}

juce::FillType fillWith(const juce::Image& gradient, juce::Rectangle<float> chip)
{
    const auto inside = gradient.getBounds().reduced(border).toFloat();
    return {gradient, juce::RectanglePlacement{juce::RectanglePlacement::stretchToFit}.getTransformToFit(inside, chip)};
}

} // namespace iconsequence::patterns
