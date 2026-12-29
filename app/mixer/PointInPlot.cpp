#include "PointInPlot.h"

namespace iconsequence::mixer::point {

juce::Point<float> keptInside(const TonePlot& plot, juce::Point<float> place)
{
    return plot.area().reduced(radius).getConstrainedPoint(place);
}

void drawCircle(juce::Graphics& g, juce::Point<float> middle, juce::Colour colour)
{
    const auto circle = juce::Rectangle<float>{2 * radius, 2 * radius}.withCentre(middle);
    g.setColour(colour);
    g.fillEllipse(circle);
    g.setColour(look::colour::text);
    g.drawEllipse(circle.reduced(0.75f), look::size::outline);
}

void drawRing(juce::Graphics& g, juce::Point<float> middle)
{
    g.setColour(look::colour::text.withMultipliedAlpha(0.6f));
    g.drawEllipse(juce::Rectangle<float>{28, 28}.withCentre(middle), look::size::outline);
}

void drawInNote(juce::Graphics& g, juce::Point<float> middle)
{
    constexpr int width = 30;
    const juce::Graphics::ScopedSaveState aroundPoint{g};
    g.addTransform(juce::AffineTransform::translation(middle));
    look::drawInNote(g, juce::Rectangle<int>{width, width}.withCentre({}));
}

} // namespace iconsequence::mixer::point
