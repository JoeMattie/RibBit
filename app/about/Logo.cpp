#include "Logo.h"

#include <LogoData.h>

namespace iconsequence {

Logo::Logo(juce::Justification whereInBounds) : justification(whereInBounds)
{
    const auto xml = juce::parseXML(LogoData::ribbitlogoslotsondark_svg);
    for (const auto* square : xml->getChildWithTagNameIterator("rect")) {
        squares.push_back({static_cast<int>(square->getDoubleAttribute("x")),
                           static_cast<int>(square->getDoubleAttribute("y")),
                           juce::Colour::fromString("ff" + square->getStringAttribute("fill").substring(1))});
        gap = 1.0f - static_cast<float>(square->getDoubleAttribute("width"));
        corner = static_cast<float>(square->getDoubleAttribute("rx"));
    }
    setTitle("RibBit");
    setInterceptsMouseClicks(false, false);
}

void Logo::paint(juce::Graphics& g)
{
    const auto inWindow = getTopLevelComponent()->getLocalArea(this, getLocalBounds().toFloat());
    const auto pixels = g.getInternalContext().getPhysicalPixelScaleFactor(); // For one unit of this component.
    const auto inPixels = inWindow * (pixels * static_cast<float>(getWidth()) / inWindow.getWidth());

    // From here on, everything is drawn in pixels of the screen, counted from the corner of the window. Half a pixel
    // would be cut off, so only the whole ones inside count. Rounding may have moved an edge by a hair.
    g.addTransform(juce::AffineTransform::translation(-inPixels.getPosition()).scaled(1.0f / pixels));
    const auto area = inPixels.expanded(0.01f).getLargestIntegerWithin();
    const auto step = juce::jmin(area.getWidth() / columns, area.getHeight() / rows);

    // The gaps are much thinner than a pixel. They stay that thin, and only make the edges of the squares darker.
    const auto pixelsPerSquare = static_cast<float>(step);
    const auto all = justification.appliedToRectangle(juce::Rectangle{columns * step, rows * step}, area);
    if (look::colour::logoPlate != look::colour::panel) {
        g.setColour(look::colour::logoPlate);
        g.fillRoundedRectangle(area.withRight(std::min(area.getRight(), all.getRight() + step)).toFloat(),
                               pixelsPerSquare);
    }
    for (const auto& square : squares) {
        g.setColour(square.colour);
        const juce::Point place{all.getX() + square.column * step, all.getY() + square.row * step};
        const auto withGap = juce::Rectangle{step, step}.withPosition(place).toFloat();
        g.fillRoundedRectangle(withGap.reduced(gap / 2 * pixelsPerSquare), corner * pixelsPerSquare);
    }
}

std::unique_ptr<juce::AccessibilityHandler> Logo::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::image);
}

} // namespace iconsequence
