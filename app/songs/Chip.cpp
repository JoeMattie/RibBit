#include "Chip.h"

namespace iconsequence::songs {

namespace {
juce::Colour light(float share) { return juce::Colours::white.withAlpha(share); }
juce::Colour shade(float share) { return juce::Colours::black.withAlpha(share); }

// Drawn as if the chip were 66 x 33.
void paintLine(juce::Graphics& g, juce::Rectangle<float> area, float line)
{
    juce::Path shine;
    shine.startNewSubPath(4.0f, 22.0f);
    shine.quadraticTo(4.5f, 26.8f, 9.0f, 26.8f);
    shine.lineTo(57.0f, 26.8f);
    shine.quadraticTo(61.5f, 26.8f, 62.0f, 22.0f);
    const auto scale = area.getWidth() / 66.0f;
    shine.applyTransform(juce::AffineTransform::scale(scale, area.getHeight() / 33.0f).translated(area.getPosition()));
    g.setColour(light(line));
    g.strokePath(shine, juce::PathStrokeType{1.4f * scale});
}
} // namespace

// It is lit from above. Light and shade lie over the fill, so that they suit any.
void paintChip(juce::Graphics& g, juce::Rectangle<float> area, const juce::FillType& fill, float line)
{
    const auto corner = chipCorner * (area.getWidth() / chipWidth);
    g.setFillType(fill);
    g.fillRoundedRectangle(area, corner);

    juce::ColourGradient shades{light(0.3f), area.getTopLeft(), shade(0.5f), area.getBottomLeft(), false};
    shades.addColour(0.14, light(0));
    shades.addColour(0.8, shade(0));
    shades.addColour(0.9, shade(0.3f));
    g.setGradientFill(shades);
    g.fillRoundedRectangle(area, corner);

    if (line > 0)
        paintLine(g, area, line);
}

} // namespace iconsequence::songs
