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

juce::Font PedalDesign::fontOfButtons() const
{
    return hasBoldButtons ? look::font::label().boldened() : look::font::label();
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

void drawInNoteOnPedal(juce::Graphics& g, juce::Rectangle<int> field, float corner)
{
    look::drawInNote(g, insideLineAround(look::colour::automation, g, field, corner), corner);
}

} // namespace iconsequence::mixer
