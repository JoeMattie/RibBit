#include "PedalDesign.h"

namespace iconsequence::mixer {

namespace {
constexpr float darkLine = 1.5f;
const juce::Colour dark{0xff0b0e12}, letters{0xffffffff};

juce::Rectangle<int> insideDarkLine(juce::Graphics& g, juce::Rectangle<int> field)
{
    g.setColour(dark);
    g.drawRoundedRectangle(field.toFloat().reduced(darkLine / 2), look::size::corner, darkLine);
    return field.reduced(1);
}
} // namespace

juce::Path outlineOf(const juce::Path& line, const juce::PathStrokeType& stroke)
{
    constexpr float accuracy = PedalPicture::pixelsPerUnit;
    juce::Path outline;
    stroke.createStrokedPath(outline, line, {}, accuracy);
    return outline;
}

void drawOnPedal(juce::Graphics& g, const juce::String& text, juce::Rectangle<int> area, juce::Justification where)
{
    constexpr bool endsWithDots = false;
    g.setColour(dark.withAlpha(0.7f));
    g.drawText(text, area.translated(0, 1), where, endsWithDots);
    g.setColour(letters);
    g.drawText(text, area, where, endsWithDots);
}

void drawTouched(juce::Graphics& g, juce::Rectangle<int> field, bool isHeld)
{
    g.setColour(juce::Colours::white.withAlpha(isHeld ? 0.16f : 0.08f));
    g.fillRoundedRectangle(field.toFloat(), look::size::corner);
}

void drawFocusOnPedal(juce::Graphics& g, juce::Rectangle<int> field)
{
    const auto ring = insideDarkLine(g, field).toFloat().reduced(look::size::focusRing / 2);
    g.setColour(look::colour::focus);
    g.drawRoundedRectangle(ring, look::size::corner, look::size::focusRing);
}

void drawInNoteOnPedal(juce::Graphics& g, juce::Rectangle<int> field)
{
    look::drawInNote(g, insideDarkLine(g, field));
}

} // namespace iconsequence::mixer
