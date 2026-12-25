#include "PatternGradient.h"
#include "../grid/SlotMarks.h"
#include "../grid/StopLines.h"
#include "../look/Oklab.h"

#include <algorithm>

namespace iconsequence::patterns {

namespace {
// Everything to tune is here. Every note is a point of colour in the middle of its slot, and every point of the picture
// is the average of all notes. A note at distance d counts 1 / (d^2 + softness^2)^2.
struct Rule {
    double width = 132.0, height = 66.0; // Of the chip on which the distances count.
    double softness = 7.0;
    double instrumentShare = 0.32; // Of a point's colour. The rest is the note's fill.
};
constexpr Rule rule{};

// The blend is so soft that a picture with more pixels looks the same.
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
    std::array<float, 3> colour; // OKLab
};

std::vector<Point> pointsOf(const ColouredPattern& pattern)
{
    std::vector<Point> points;
    for (int track = 0; track < tracksInPattern; ++track)
        for (int step = 0; step < stepCount; ++step)
            if (const auto& note = pattern[static_cast<size_t>(track)][static_cast<size_t>(step)]) {
                const auto fill = look::oklabOf(note->fill), instrument = look::oklabOf(note->instrument);
                const auto mixed = [](double ofFill, double ofInstrument) {
                    return static_cast<float>(ofFill + (ofInstrument - ofFill) * rule.instrumentShare);
                };
                points.push_back({{track, step},
                                  {mixed(fill.lightness, instrument.lightness), mixed(fill.a, instrument.a),
                                   mixed(fill.b, instrument.b)}});
            }
    return points;
}

// The sums over all notes for one row of pixels.
struct Sums {
    std::array<float, width> weight{}, lightness{}, a{}, b{};

    void add(const float* weights, const std::array<float, 3>& colour)
    {
        for (size_t x = 0; x < width; ++x) {
            weight[x] += weights[x];
            lightness[x] += weights[x] * colour[0];
            a[x] += weights[x] * colour[1];
            b[x] += weights[x] * colour[2];
        }
    }

    juce::Colour averageAt(size_t x) const
    {
        return look::onScreen(look::lightOf(
            look::Oklab{.lightness = lightness[x] / weight[x], .a = a[x] / weight[x], .b = b[x] / weight[x]}));
    }
};
} // namespace

ColouredPattern colouredPattern(const Pattern& pattern)
{
    ColouredPattern coloured;
    const auto fill = [&coloured](SlotPosition from, SlotPosition to, Pitch pitch, InstrumentNumber instrument) {
        const auto colours = grid::noteColours(pitch, instrument);
        for (int step = from.step; step <= to.step; ++step)
            coloured[static_cast<size_t>(from.track)][static_cast<size_t>(step)] = {colours.fill, colours.border};
    };

    for (int track = 0; track < tracksInPattern; ++track)
        for (int step = 0; step < stepCount; ++step)
            if (const auto* note = std::get_if<Note>(&pattern.at({track, step})))
                fill({track, step}, {track, step}, note->pitch, note->instrument);

    SlotGrid alone;
    alone.setRow(0, pattern);
    for (const auto& line : grid::stopLines(alone))
        fill(line.from, line.to, line.pitch, line.instrument);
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
        Sums sums;
        for (const auto& point : points)
            sums.add(weights.alongRow(y, point.place), point.colour);
        for (int x = 0; x < width; ++x)
            pixels.setPixelColour(x, y, sums.averageAt(static_cast<size_t>(x)));
    }
    return picture;
}

juce::FillType fillWith(const juce::Image& gradient, juce::Rectangle<float> chip)
{
    const auto inside = gradient.getBounds().reduced(border).toFloat();
    return {gradient, juce::RectanglePlacement{juce::RectanglePlacement::stretchToFit}.getTransformToFit(inside, chip)};
}

} // namespace iconsequence::patterns
