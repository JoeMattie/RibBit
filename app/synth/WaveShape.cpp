#include "WaveShape.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace iconsequence {

namespace {
constexpr int fewestPoints = 96;
constexpr int stepsOfCrunch = 16;
constexpr int fewestSpikes = 42; // Of noise.
constexpr int burstsOfClap = 3;

// Reads the wave as it is on a very low note, with all its harmonics.
constexpr double lowNote = 1e-6;

// Where a place in the wave goes when its first half takes this part of the cycle. All of them run from 0 to 1.
double placed(double inWave, double width)
{
    return inWave < 0.5 ? inWave * 2 * width : 1 - (1 - inWave) * 2 * (1 - width);
}

// As high as the picture, whatever the highest and the lowest are. Width moves the points and never their heights, so
// that no peak gets lost where the wave is narrow.
WaveShape curve(juce::Rectangle<float> area, const std::vector<double>& heights, double width)
{
    const auto [lowest, highest] = std::ranges::minmax(heights);
    const auto range = highest - lowest;
    const auto heightOf = [&](double value) {
        const auto place = range > 0 ? (value - lowest) / range : 0.5; // A drawn wave can be flat.
        return area.getBottom() - static_cast<float>(place) * area.getHeight();
    };
    WaveShape shape{.line = {}, .silence = heightOf(0)};
    for (size_t index = 0; index < heights.size(); ++index) {
        const auto place = placed(static_cast<double>(index) / static_cast<double>(heights.size() - 1), width);
        const juce::Point<float> next{area.getX() + static_cast<float>(place) * area.getWidth(),
                                      heightOf(heights[index])};
        if (index == 0)
            shape.line.startNewSubPath(next);
        else
            shape.line.lineTo(next);
    }
    return shape;
}

// Straight lines, because the overshoot of the real wave at its edges would make the picture flicker while Width moves.
WaveShape pulse(juce::Rectangle<float> area, double width)
{
    const auto edge = area.getX() + static_cast<float>(width) * area.getWidth();
    juce::Path path;
    path.startNewSubPath(area.getX(), area.getCentreY());
    path.lineTo(area.getTopLeft());
    path.lineTo(edge, area.getY());
    path.lineTo(edge, area.getBottom());
    path.lineTo(area.getBottomRight());
    return {.line = std::move(path), .silence = area.getCentreY()};
}

std::vector<double> oneCycle(const Wave& wave, int points)
{
    const auto& layer = wave.table->layerFor(lowNote);
    std::vector<double> heights;
    for (int point = 0; point < points; ++point) {
        const auto inLoop = wave.loopsPerCycle * static_cast<double>(point) / points;
        heights.push_back(layer.at(inLoop - std::floor(inLoop)));
    }
    return heights;
}

// Random, but the same every time, so that the picture does not flicker.
std::vector<double> randomHeights(int count)
{
    juce::Random random{1};
    std::vector<double> heights(static_cast<size_t>(count));
    std::ranges::generate(heights, [&] { return random.nextDouble() * 2 - 1; });
    return heights;
}

std::vector<double> crunchSteps(int points)
{
    const auto random = randomHeights(stepsOfCrunch);
    std::vector<double> heights;
    for (int point = 0; point < points; ++point)
        heights.push_back(random[static_cast<size_t>(point * stepsOfCrunch / points)] < 0 ? -1 : 1);
    return heights;
}

std::vector<double> clapBursts(int spikes)
{
    const auto burstLength = spikes / burstsOfClap;
    auto heights = randomHeights(burstLength * burstsOfClap);
    for (int spike = 0; spike < burstLength * burstsOfClap; ++spike)
        heights[static_cast<size_t>(spike)] *= std::pow(1 - static_cast<double>(spike % burstLength) / burstLength, 2);
    return heights;
}

std::vector<double> pulseHeights(int points)
{
    std::vector<double> heights(static_cast<size_t>(points), 1);
    std::fill(heights.begin() + points / 2, heights.end(), -1);
    return heights;
}

// Around the middle that the sound of it rests at, whose constant part nobody hears.
std::vector<double> drawnHeights(const std::vector<std::int16_t>& points)
{
    std::vector<double> heights(points.begin(), points.end());
    const auto ends = (heights.front() + heights.back()) / 2; // Half of a line belongs to each of them.
    const auto sum = std::accumulate(heights.begin() + 1, heights.end() - 1, ends);
    const auto middle = sum / static_cast<double>(heights.size() - 1);
    for (auto& height : heights)
        height -= middle;
    return heights;
}

// Of the wave at 50%.
std::vector<double> heightsOf(const WaveLook& look, int points)
{
    if (look.points.size() >= DrawnWave::fewestPoints)
        return drawnHeights(look.points);
    const auto& wave = waveOf(look.waveform);
    switch (wave.kind) {
    case Wave::Kind::table:
        return oneCycle(wave, points);
    case Wave::Kind::pulse:
        return pulseHeights(points);
    case Wave::Kind::crunch:
        return crunchSteps(points);
    case Wave::Kind::hiss:
        return randomHeights(points);
    case Wave::Kind::clap:
        return clapBursts(points);
    }
    return {};
}

double widthAsPart(const WaveLook& look)
{
    return hasWidth(look.waveform) ? look.width / 100 : 0.5;
}
} // namespace

WaveShape waveShape(const WaveLook& look, juce::Rectangle<float> area)
{
    if (waveOf(look.waveform).kind == Wave::Kind::pulse)
        return pulse(area, widthAsPart(look));
    const auto points = std::max(fewestPoints, juce::roundToInt(area.getWidth()));
    const auto spikes = std::max(fewestSpikes, juce::roundToInt(area.getWidth() / 3));
    return curve(area, heightsOf(look, hasWidth(look.waveform) ? points : spikes), widthAsPart(look));
}

std::vector<juce::Point<float>> waveCorners(const WaveLook& look, int points)
{
    const auto heights = heightsOf(look, points);
    double highest = 0;
    for (const auto height : heights)
        highest = std::max(highest, std::abs(height));
    std::vector<juce::Point<float>> corners;
    for (size_t index = 0; index < heights.size(); ++index) {
        const auto inWave = static_cast<double>(index) / static_cast<double>(heights.size() - 1);
        corners.emplace_back(static_cast<float>(placed(inWave, widthAsPart(look))),
                             highest > 0 ? static_cast<float>(heights[index] / highest) : 0.0f);
    }
    return corners;
}

} // namespace iconsequence
