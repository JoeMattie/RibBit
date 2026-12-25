#include "Logo.h"

#include <LogoData.h>

namespace iconsequence {

namespace {
constexpr int smallestWithGaps = 8; // Pixels for one square, as in the app's icon.
}

Logo::Logo(juce::Justification whereInBounds)
    : justification(whereInBounds),
      plain(read(LogoData::ribbitlogoondark_svg)),
      withGaps(read(LogoData::ribbitlogoslotsondark_svg))
{
    setTitle("RibBit");
    setInterceptsMouseClicks(false, false);
}

Logo::Drawing Logo::read(const char* svg)
{
    Drawing drawing;
    const auto xml = juce::parseXML(svg);
    for (const auto* square : xml->getChildWithTagNameIterator("rect")) {
        drawing.squares.push_back({static_cast<int>(square->getDoubleAttribute("x")),
                                   static_cast<int>(square->getDoubleAttribute("y")),
                                   juce::Colour::fromString("ff" + square->getStringAttribute("fill").substring(1))});
        drawing.gap = 1.0f - static_cast<float>(square->getDoubleAttribute("width"));
        drawing.corner = static_cast<float>(square->getDoubleAttribute("rx"));
    }
    return drawing;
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

    const auto& drawing = step < smallestWithGaps ? plain : withGaps;
    const auto partOfStep = [step](float share) { return juce::roundToInt(share * static_cast<float>(step)); };
    const auto gap = drawing.gap > 0 ? juce::jmax(1, partOfStep(drawing.gap)) : 0;
    const auto corner = static_cast<float>(partOfStep(drawing.corner));
    const auto all = justification.appliedToRectangle(juce::Rectangle{columns * step - gap, rows * step - gap}, area);
    for (const auto& square : drawing.squares) {
        g.setColour(square.colour);
        const juce::Point place{all.getX() + square.column * step, all.getY() + square.row * step};
        g.fillRoundedRectangle(juce::Rectangle{step - gap, step - gap}.withPosition(place).toFloat(), corner);
    }
}

std::unique_ptr<juce::AccessibilityHandler> Logo::createAccessibilityHandler()
{
    return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::image);
}

} // namespace iconsequence
