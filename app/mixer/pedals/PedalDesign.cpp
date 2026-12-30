#include "PedalDesign.h"

namespace iconsequence::mixer {

namespace {
juce::Colour aroundRing(juce::Colour ring)
{
    return ring.getPerceivedBrightness() > 0.5f ? juce::Colour{0xff0b0e12} : juce::Colours::white;
}

// Draws a line that is dark around a light ring, and light around a dark one. Gives the place for the ring.
juce::Rectangle<int> insideLineAround(juce::Colour ring, juce::Graphics& g, juce::Rectangle<int> field,
                                      float corner = look::size::corner)
{
    constexpr float width = 1.5f;
    g.setColour(aroundRing(ring));
    g.drawRoundedRectangle(field.toFloat().reduced(width / 2), corner, width);
    return field.reduced(1);
}

// The words of a control stand close to its edge, so both together take no more room than one of them. The line between
// them is dark or light, because the ring of a dark skin would not show on a dark pedal.
void drawBothEdges(juce::Graphics& g, juce::Rectangle<int> field, float corner)
{
    constexpr float forNote = 1.5f, between = 0.5f, forKeyboard = 1.5f;
    const auto drawRing = [&](juce::Colour colour, float fromSide, float width) {
        g.setColour(colour);
        g.drawRoundedRectangle(field.toFloat().reduced(fromSide + width / 2), corner, width);
    };
    drawRing(look::colour::focus, forNote + between, forKeyboard);
    drawRing(aroundRing(look::colour::focus), forNote, between);
    look::drawInNote(g, field, corner, forNote);
}
} // namespace

juce::Path lineFrom(PedalPicture::File svg)
{
    const auto drawing = juce::parseXML(juce::String::fromUTF8(svg.data, svg.size));
    const auto* line = drawing == nullptr ? nullptr : drawing->getChildByName("path");
    jassert(line != nullptr);
    return line == nullptr ? juce::Path{} : juce::Drawable::parseSVGPath(line->getStringAttribute("d"));
}

juce::Path outlineOf(const juce::Path& line, const juce::PathStrokeType& stroke)
{
    constexpr float accuracy = PedalPicture::pixelsPerUnit;
    juce::Path outline;
    stroke.createStrokedPath(outline, line, {}, accuracy);
    return outline;
}

juce::Font PedalDesign::fontOfButtons(bool isLit) const
{
    const bool isBold = hasBoldButtons || (isLit && hasBoldLitButtons);
    return isBold ? look::font::label().boldened() : look::font::label();
}

juce::Font PedalDesign::fontOf(const Button& button, bool isOn) const
{
    return button.font ? *button.font : fontOfButtons(isOn);
}

const PedalPicture& PedalDesign::pictureOf(const Button& button, bool isOn) const
{
    if (const auto& own = isOn ? button.on : button.off)
        return *own;
    if (button.pictures != nullptr)
        return isOn ? button.pictures->on : button.pictures->off;
    return (isOn ? buttonOn : buttonOff).value();
}

void drawOnPedal(juce::Graphics& g, const PedalLetters& letters, const juce::String& text,
                 juce::Rectangle<int> area, juce::Justification where)
{
    constexpr bool endsWithDots = false;
    g.setColour(letters.edge);
    g.drawText(text, area.translated(0, 1), where, endsWithDots);
    g.setColour(letters.colour);
    g.drawText(text, area, where, endsWithDots);
}

void drawOnPedal(juce::Graphics& g, const PedalLetters& letters, const juce::Path& sign)
{
    g.setColour(letters.edge);
    g.fillPath(sign, juce::AffineTransform::translation(0, 1));
    g.setColour(letters.colour);
    g.fillPath(sign);
}

void drawLampApart(juce::Graphics& g, const PedalDesign& pedal, bool isOn)
{
    if (const auto& picture = isOn ? pedal.lampOn : pedal.lampOff)
        picture->draw(g, pedal.lamp);
    g.setFont(pedal.fontOfButtons());
    drawOnPedal(g, pedal.lettersOfSwitch(), "On", pedal.slideSwitch->wordOfLamp, juce::Justification::centred);
}

void drawTouched(juce::Graphics& g, const PedalLetters& letters, juce::Rectangle<int> field, bool isHeld)
{
    g.setColour(letters.colour.withAlpha(isHeld ? 0.16f : 0.08f));
    g.fillRoundedRectangle(field.toFloat(), look::size::corner);
}

void drawFocusOnPedal(juce::Graphics& g, juce::Rectangle<int> field, float corner)
{
    const auto inside = insideLineAround(look::colour::focus, g, field, corner);
    const auto ring = inside.toFloat().reduced(look::size::focusRing / 2);
    g.setColour(look::colour::focus);
    g.drawRoundedRectangle(ring, corner, look::size::focusRing);
}

void drawEdgeOnPedal(juce::Graphics& g, const juce::Path& line, juce::Colour colour)
{
    constexpr float besideRing = 1;
    const auto fill = [&](juce::Colour with, float width) {
        g.setColour(with);
        g.fillPath(outlineOf(line, juce::PathStrokeType{width}));
    };
    fill(aroundRing(colour), look::size::focusRing + 2 * besideRing);
    fill(colour, look::size::focusRing);
}

void drawEdgesOnPedal(juce::Graphics& g, juce::Rectangle<int> field, EdgesOnPedal edges, float corner)
{
    if (edges.hasKeyboard && edges.isInNote)
        drawBothEdges(g, field, corner);
    else if (edges.hasKeyboard)
        drawFocusOnPedal(g, field, corner);
    else if (edges.isInNote)
        look::drawInNote(g, insideLineAround(look::colour::automation, g, field, corner), corner);
}

} // namespace iconsequence::mixer
