#include "Digits.h"
#include "Chip.h"
#include "ColumnBox.h"

#include <algorithm>
#include <cmath>

namespace iconsequence::songs {

DigitShapes digitShapes()
{
    JUCE_ASSERT_MESSAGE_THREAD
    const auto font = look::font::label().boldened();
    DigitShapes shapes{.outlines = {}, .widths = {}, .ascent = font.getAscent(), .height = font.getHeight()};
    for (size_t digit = 0; digit < shapes.outlines.size(); ++digit) {
        juce::GlyphArrangement line;
        line.addLineOfText(font, juce::String(digit), 0, 0);
        line.getGlyph(0).createPath(shapes.outlines[digit]);
        shapes.widths[digit] = line.getGlyph(0).getRight();
    }
    return shapes;
}

void fillNumber(juce::Graphics& g, juce::Rectangle<float> chip, int number, const DigitShapes& digits)
{
    const auto placeOf = [](juce::juce_wchar digit) { return static_cast<size_t>(digit - '0'); };
    const auto scale = std::min(chip.getWidth() / chipWidth, chip.getHeight() / chipHeight);
    const auto area = chip.withTrimmedBottom(1.5f * scale);
    const auto name = patternName(number);
    float width = 0;
    for (const auto digit : name)
        width += digits.widths.at(placeOf(digit)) * scale;

    auto left = area.getCentreX() - width / 2;
    const auto baseline = std::round(area.getCentreY() + (digits.ascent - digits.height / 2) * scale); // Like JUCE
    for (const auto digit : name) {
        g.fillPath(digits.outlines.at(placeOf(digit)), juce::AffineTransform::scale(scale).translated(left, baseline));
        left += digits.widths.at(placeOf(digit)) * scale;
    }
}

} // namespace iconsequence::songs
