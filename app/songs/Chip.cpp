#include "Chip.h"

namespace iconsequence::songs {

namespace {
juce::Colour light(float share) { return juce::Colours::white.withAlpha(share); }
juce::Colour shade(float share) { return juce::Colours::black.withAlpha(share); }

// It is lit from above. Metal, light and shade lie over the fill, so that they suit any.
void paintLit(juce::Graphics& g, juce::Rectangle<float> area, float corner, const ChipLook& look, ChipMetals& metals,
              ChipBorder border, const juce::ColourGradient& lightAndShade)
{
    g.setFillType(look.fill);
    g.fillRoundedRectangle(area, corner);
    if (look.metal.strength > 0)
        metals.draw(g, area, look.metal.chordHeight, border, look.metal.strength);
    g.setGradientFill(lightAndShade);
    g.fillRoundedRectangle(area, corner);
}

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

void paintChip(juce::Graphics& g, juce::Rectangle<float> area, const ChipLook& look, ChipMetals& metals, float line)
{
    // Metal has a light and a border of its own. The more of it there is, the less is left of these.
    const auto left = 1 - look.metal.strength, shadeLeft = 1 - 0.6f * look.metal.strength;
    juce::ColourGradient shades{light(0.3f * left), area.getTopLeft(), shade(0.5f * shadeLeft), area.getBottomLeft(),
                                false};
    shades.addColour(0.14, light(0));
    shades.addColour(0.8, shade(0));
    shades.addColour(0.9, shade(0.3f * shadeLeft));
    paintLit(g, area, chipCorner * (area.getWidth() / chipWidth), look, metals, ChipBorder::steel, shades);
    if (left > 0)
        paintLine(g, area, line * left);
}

SmallChips::SmallChips(float slotWidth, float slotHeight)
    : gap(std::max(0.3f, 0.0545f * slotWidth)), corner(0.087f * slotWidth)
{
    const auto way = juce::jlimit(0.0f, 1.0f, (slotHeight - 2.6f) / 2.6f);
    top = 0.18f + 0.07f * way;
    bottom = 0.2f + 0.1f * way;
}

juce::Rectangle<float> SmallChips::chipIn(juce::Rectangle<int> slot) const
{
    return slot.toFloat().withTrimmedRight(gap).withTrimmedBottom(gap);
}

void SmallChips::paint(juce::Graphics& g, juce::Rectangle<float> area, const ChipLook& look, ChipMetals& metals) const
{
    juce::ColourGradient shades{light(top), area.getTopLeft(), shade(bottom), area.getBottomLeft(), false};
    shades.addColour(0.28, light(0));
    shades.addColour(0.62, shade(0));
    paintLit(g, area, corner, look, metals, ChipBorder::none, shades);
}

} // namespace iconsequence::songs
