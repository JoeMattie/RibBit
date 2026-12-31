#include "Chip.h"
#include "../patterns/GlassChip.h"

#include <cmath>

namespace iconsequence::songs {

namespace {
juce::Colour light(float share) { return juce::Colours::white.withAlpha(share); }
juce::Colour shade(float share) { return juce::Colours::black.withAlpha(share); }

// It is lit from above. Metal, light and shade lie over the fill, so that they suit any.
void paintLit(juce::Graphics& g, juce::Rectangle<float> area, float corner, const ChipLook& look, ChipTools& tools,
              ChipBorder border, const juce::ColourGradient& lightAndShade)
{
    g.setFillType(look.fill);
    g.fillRoundedRectangle(area, corner);
    if (look.metal.strength > 0)
        tools.metals.draw(g, area, look.metal.chordHeight, border, look.metal.strength);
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

// The chip of a pattern with automation notes. paintPlain(g, left) draws it without glass. Its line of light and its
// dark lower edge have only the strength that is left beside the glass, so they run out sooner than the rest.
template <typename PaintPlain>
void paintGlass(juce::Graphics& g, juce::Rectangle<float> area, const ChipLook& look, ChipTools& tools,
                const PaintPlain& paintPlain)
{
    const auto perUnit = g.getInternalContext().getPhysicalPixelScaleFactor();
    const auto pixels = [perUnit](float length) { return std::max(1.0f, std::round(length * perUnit * 64) / 64); };
    const juce::Point size{pixels(area.getWidth()), pixels(area.getHeight())};
    const FinishedChips::Kind kind{look.fill.image, look.fill.colour, look.metal,        look.glass,
                                   look.behind,     look.label,       look.numberToLeft, size};
    const auto picture = tools.finished.get(kind, [&](const juce::ImageType& type) {
        patterns::GlassChip chip{look.glass, size, {}, {}, look.behind, {}};
        const auto imageWith = [&](const auto& paint) {
            const auto bounds = chip.pixels();
            juce::Image image{juce::Image::ARGB, bounds.getWidth(), bounds.getHeight(), true,
                              juce::SoftwareImageType{}};
            juce::Graphics own{image};
            own.addTransform(juce::AffineTransform::translation(-area.getPosition())
                                 .scaled(size.x / area.getWidth(), size.y / area.getHeight()));
            paint(own);
            return image;
        };
        if (!look.glass.isAlone) {
            chip.plain = imageWith([&](juce::Graphics& own) { paintPlain(own, 1 - look.glass.share()); });
            chip.below = imageWith([&](juce::Graphics& own) {
                own.setFillType(look.fill);
                own.fillRect(area.expanded(1));
                if (look.metal.strength > 0) // Without its border, which runs out with the plain chip.
                    tools.metals.draw(own, area, look.metal.chordHeight, ChipBorder::none, look.metal.strength);
            });
        }
        if (look.label.isNotEmpty())
            chip.number = imageWith([&](juce::Graphics& own) {
                fillNumber(own, area.translated(-look.numberToLeft, 0), look.label, tools.digits);
            });
        return patterns::pictureOf(chip, type);
    });
    g.setOpacity(1);
    g.drawImage(picture, area.withSize(static_cast<float>(picture.getWidth()) * area.getWidth() / size.x,
                                       static_cast<float>(picture.getHeight()) * area.getHeight() / size.y));
}
} // namespace

void paintChip(juce::Graphics& g, juce::Rectangle<float> area, const ChipLook& look, ChipTools& tools, float line,
               float lowerEdge)
{
    if (look.glass.isThere())
        return paintGlass(g, area, look, tools, [&](juce::Graphics& own, float strength) {
            paintChip(own, area, {look.fill, look.metal}, tools, line * strength, strength);
        });

    // Metal has a light and a border of its own. The more of it there is, the less is left of these.
    const auto left = 1 - look.metal.strength, shadeLeft = 1 - 0.6f * look.metal.strength;
    juce::ColourGradient shades{light(0.3f * left), area.getTopLeft(), shade(0.5f * shadeLeft * lowerEdge),
                                area.getBottomLeft(), false};
    shades.addColour(0.14, light(0));
    shades.addColour(0.8, shade(0));
    shades.addColour(0.9, shade(0.3f * shadeLeft * lowerEdge));
    paintLit(g, area, chipCorner * (area.getWidth() / chipWidth), look, tools, ChipBorder::steel, shades);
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

void SmallChips::paint(juce::Graphics& g, juce::Rectangle<float> area, const ChipLook& look, ChipTools& tools,
                       float lowerEdge) const
{
    if (look.glass.isThere())
        return paintGlass(g, area, look, tools, [&](juce::Graphics& own, float strength) {
            paint(own, area, {look.fill, look.metal}, tools, strength);
        });

    juce::ColourGradient shades{light(top), area.getTopLeft(), shade(bottom * lowerEdge), area.getBottomLeft(), false};
    shades.addColour(0.28, light(0));
    shades.addColour(0.62, shade(0));
    paintLit(g, area, corner, look, tools, ChipBorder::none, shades);
}

} // namespace iconsequence::songs
