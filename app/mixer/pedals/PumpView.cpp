#include "PumpView.h"
#include "synth/mix/PumperEffect.h"

#include <algorithm>

namespace iconsequence::mixer {

namespace {
constexpr int pointsOfRound = WatchedRound::pointCount, firstBeat = 12;
constexpr int topOfLine = 3, lowestRow = PointScreen::rows - 1; // The marks of the beat are above the line.
constexpr int heightOfAll = PointScreen::rows - topOfLine;
constexpr int faintLight = 1, mediumLight = 2, fullLight = 3;

float gainAt(const Pumper& pumper, float share)
{
    constexpr double shortestWay = 0.5 / pointsOfRound; // A quicker one could not be seen.
    return gainInRound(pumper, static_cast<double>(share), shortestWay);
}

int rowOf(float gain)
{
    return lowestRow - juce::roundToInt(gain * (heightOfAll - 1));
}

struct Canvas {
    PointScreen::Points points{};

    int& at(int column, int row) { return points[static_cast<size_t>(row * PointScreen::columns + column)]; }

    // Both ends are in it, and all that lies beside the screen is left out.
    void fill(juce::Range<int> across, juce::Range<int> down, int light)
    {
        for (int row = std::max(0, down.getStart()); row <= std::min(lowestRow, down.getEnd()); ++row)
            for (int column = std::max(0, across.getStart());
                 column <= std::min(PointScreen::columns - 1, across.getEnd()); ++column)
                at(column, row) = light;
    }
};
} // namespace

PointScreen::Points pumpView(const Pumper& pumper, const HeardRound::Picture& round)
{
    Canvas canvas;
    int rowBefore = 0;
    for (int column = 0; column < PointScreen::columns; ++column) {
        const int point = (column - firstBeat + pointsOfRound) % pointsOfRound;
        const float gain = gainAt(pumper, (static_cast<float>(point) + 0.5f) / pointsOfRound);
        const float loudness = round.loudness[static_cast<size_t>(point)] * heightOfAll;
        const auto bar = [&](float height, int light) {
            canvas.fill({column, column}, {PointScreen::rows - juce::roundToInt(height), lowestRow}, light);
        };
        bar(loudness, faintLight);
        bar(loudness * gain, mediumLight);

        const int row = rowOf(gain);
        if (column > 0 && row != rowBefore) { // Without a gap where it is steep.
            const int besideBefore = rowBefore + (row > rowBefore ? 1 : -1);
            canvas.fill({column, column}, juce::Range<int>::between(row, besideBefore), fullLight);
        }
        canvas.at(column, row) = fullLight;
        rowBefore = row;
    }
    for (const int beat : {firstBeat, firstBeat + pointsOfRound}) {
        canvas.fill({beat - 1, beat + 1}, {0, 0}, fullLight);
        canvas.at(beat, 1) = fullLight;
        for (int row = topOfLine; row <= lowestRow; row += 2)
            canvas.at(beat, row) = std::max(canvas.at(beat, row), faintLight);
    }
    if (round.share) {
        const int column = std::min(firstBeat + static_cast<int>(*round.share * pointsOfRound),
                                    firstBeat + pointsOfRound - 1);
        const int row = std::min(lowestRow - 1, rowOf(gainAt(pumper, *round.share)));
        canvas.fill({column - 2, column + 2}, {std::max(topOfLine - 1, row - 2), row + 2}, 0);
        canvas.fill({column - 1, column + 1}, {row - 1, row + 1}, fullLight);
    }
    return canvas.points;
}

} // namespace iconsequence::mixer
