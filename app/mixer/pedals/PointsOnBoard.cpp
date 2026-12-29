#include "PointsOnBoard.h"

#include <cmath>

namespace iconsequence::mixer {

PointsOnBoard::PointsOnBoard()
{
    connect(points, *this);
}

void PointsOnBoard::show(const Effect& effect)
{
    const auto* eq = std::get_if<Eq>(&effect);
    if (eq == nullptr || !eq->isOn)
        return forgetInput();
    points.show(*eq);
}

PointsOnBoard::Points::Points()
{
    setWantsKeyboardFocus(false);
    setMouseClickGrabsKeyboardFocus(false);
    setAccessible(false);
    setViewportIgnoreDragFlag(true); // A drag here is neither for the shelf nor for the whole pedal.
}

juce::String PointsOnBoard::Points::hintBesidePoints() const
{
    return "Drag the points to change the sound. Edit and the frog show it large.";
}

// All of the chosen point stays on the screen, also when its band lies beyond the edge.
juce::Point<int> PointsOnBoard::Points::dotOf(int band) const
{
    constexpr int fromEdge = 3;
    const auto place = pointOf(band);
    const int column = static_cast<int>(std::floor(place.x / dots.size));
    const int row = dots.rowOf(1 - place.y / dots.area().getHeight());
    return {juce::jlimit(fromEdge, dots.columns - 1 - fromEdge, column),
            juce::jlimit(fromEdge, dots.rows - 1 - fromEdge, row)};
}

juce::Point<float> PointsOnBoard::Points::visiblePointOf(int band) const
{
    return (dotOf(band).toFloat() + juce::Point{0.5f, 0.5f}) * dots.size;
}

void PointsOnBoard::Points::paint(juce::Graphics& g)
{
    dots = DotsOnBoard{g};
    for (int band = 0; band < Eq::bandCount; ++band)
        if (band != chosenBand())
            paintPoint(g, band);
    paintPoint(g, chosenBand()); // Over the others.
}

// A ring, and the chosen one is a larger filled circle with dark dots around it, so that it stands out from all else.
void PointsOnBoard::Points::paintPoint(juce::Graphics& g, int band) const
{
    constexpr int across = 5, acrossChosen = 7;
    constexpr float lightOfOff = 0.45f; // As faint as in the large view.
    const auto middle = dotOf(band);
    const auto light = isOff(band) ? darkDot.interpolatedWith(lineDot, lightOfOff) : lineDot;
    const auto edge = isInNote(band) ? juce::Colour{look::colour::automation} : light;
    if (band == chosenBand()) {
        dots.drawRound(g, middle, acrossChosen + 2, darkDot);
        dots.drawRound(g, middle, acrossChosen, edge);
        dots.drawRound(g, middle, acrossChosen - 2, light);
    } else {
        dots.drawRound(g, middle, across, edge);
        dots.drawRound(g, middle, across - 2, darkDot);
    }
}

} // namespace iconsequence::mixer
