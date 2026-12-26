#include "WaveShape.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

namespace {
constexpr int pointsAcross = 96;
constexpr int stepsOfCrunch = 16;
constexpr int spikesOfNoise = 42;
constexpr int burstsOfClap = 3;

// Reads the wave as it is on a very low note, with all its harmonics.
constexpr double lowNote = 1e-6;

// Draws heights from left to right, from the lowest at the bottom to the highest at the top.
juce::Path curve(juce::Rectangle<float> area, const std::vector<double>& heights)
{
    const auto [lowest, highest] = std::ranges::minmax(heights);
    const auto scale = highest > lowest ? area.getHeight() / (highest - lowest) : 0.0;
    juce::Path path;
    for (size_t index = 0; index < heights.size(); ++index) {
        const auto place = static_cast<float>(index) / static_cast<float>(heights.size() - 1);
        const juce::Point<float> next{area.getX() + place * area.getWidth(),
                                      area.getBottom() - static_cast<float>((heights[index] - lowest) * scale)};
        if (index == 0)
            path.startNewSubPath(next);
        else
            path.lineTo(next);
    }
    return path;
}

// Straight lines, because the overshoot of the real wave at its edges would make the picture flicker while Width moves.
juce::Path pulse(juce::Rectangle<float> area, double width)
{
    const auto edge = area.getX() + static_cast<float>(width / 100) * area.getWidth();
    juce::Path path;
    path.startNewSubPath(area.getX(), area.getCentreY());
    path.lineTo(area.getTopLeft());
    path.lineTo(edge, area.getY());
    path.lineTo(edge, area.getBottom());
    path.lineTo(area.getBottomRight());
    return path;
}

// Random, but the same every time, so that the picture does not flicker.
std::vector<double> randomHeights(int count)
{
    juce::Random random{1};
    std::vector<double> heights(static_cast<size_t>(count));
    std::ranges::generate(heights, [&] { return random.nextDouble() * 2 - 1; });
    return heights;
}

std::vector<double> oneCycle(const Wave& wave)
{
    const auto& layer = wave.table->layerFor(lowNote);
    std::vector<double> heights;
    for (int point = 0; point < pointsAcross; ++point) {
        const auto inLoop = wave.loopsPerCycle * point / pointsAcross;
        heights.push_back(layer.at(inLoop - std::floor(inLoop)));
    }
    return heights;
}

std::vector<double> crunchSteps()
{
    const auto random = randomHeights(stepsOfCrunch);
    std::vector<double> heights;
    for (int point = 0; point < pointsAcross; ++point)
        heights.push_back(random[static_cast<size_t>(point * stepsOfCrunch / pointsAcross)] < 0 ? -1 : 1);
    return heights;
}

std::vector<double> clapBursts()
{
    auto heights = randomHeights(spikesOfNoise);
    const auto burstLength = spikesOfNoise / burstsOfClap;
    for (int spike = 0; spike < spikesOfNoise; ++spike)
        heights[static_cast<size_t>(spike)] *= std::pow(1 - static_cast<double>(spike % burstLength) / burstLength, 2);
    return heights;
}
} // namespace

juce::Path waveShape(Waveform waveform, double pulseWidth, juce::Rectangle<float> area)
{
    const auto& wave = waveOf(waveform);
    switch (wave.kind) {
    case Wave::Kind::table:
        return curve(area, oneCycle(wave));
    case Wave::Kind::pulse:
        return pulse(area, pulseWidth);
    case Wave::Kind::crunch:
        return curve(area, crunchSteps());
    case Wave::Kind::hiss:
        return curve(area, randomHeights(spikesOfNoise));
    case Wave::Kind::clap:
        return curve(area, clapBursts());
    }
    return {};
}

} // namespace iconsequence
