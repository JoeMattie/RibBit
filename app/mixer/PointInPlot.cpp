#include "PointInPlot.h"

namespace iconsequence::mixer {

// A slider takes no arrow key with Shift and the like either.
bool PictureWithPoints::keyPressed(const juce::KeyPress& key)
{
    const auto wayOf = [&key](int back, int on) {
        return key == juce::KeyPress{on} ? 1 : key == juce::KeyPress{back} ? -1 : 0;
    };
    const juce::Point way{wayOf(juce::KeyPress::leftKey, juce::KeyPress::rightKey),
                          wayOf(juce::KeyPress::downKey, juce::KeyPress::upKey)};
    if (way.isOrigin())
        return false;
    stepBy(way);
    return true;
}

namespace point {

Effect stepped(Effect effect, const EffectSetting& setting, int steps)
{
    if (steps != 0) // Or one between two steps would go to the nearer of them.
        setting.write(effect, juce::jlimit(setting.lowest, setting.highest, setting.read(effect) + steps));
    return effect;
}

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

void drawRing(juce::Graphics& g, juce::Point<float> middle, bool hasKeyboard)
{
    g.setColour(hasKeyboard ? look::colour::focus : look::colour::text.withMultipliedAlpha(0.6f));
    g.drawEllipse(juce::Rectangle<float>{28, 28}.withCentre(middle),
                  hasKeyboard ? look::size::focusRing : look::size::outline);
}

void drawInNote(juce::Graphics& g, juce::Point<float> middle)
{
    constexpr int width = 30;
    const juce::Graphics::ScopedSaveState aroundPoint{g};
    g.addTransform(juce::AffineTransform::translation(middle));
    look::drawInNote(g, juce::Rectangle<int>{width, width}.withCentre({}));
}

} // namespace point
} // namespace iconsequence::mixer
