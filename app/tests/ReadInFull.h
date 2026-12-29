#pragma once

#include "app.h"

namespace iconsequence::test {

// A text that is too long for its label ends with dots instead of its last words.
inline bool isReadInFull(const juce::Label& label)
{
    const auto room = label.getBorderSize().subtractedFrom(label.getLocalBounds()).toFloat();
    const auto lines = static_cast<int>(room.getHeight() / label.getFont().getHeight());
    juce::GlyphArrangement drawn;
    drawn.addFittedText(label.getFont(), label.getText(), room.getX(), room.getY(), room.getWidth(), room.getHeight(),
                        label.getJustificationType(), lines, label.getMinimumHorizontalScale());
    juce::String end;
    for (int glyph = drawn.getNumGlyphs() - 4; glyph < drawn.getNumGlyphs(); ++glyph)
        end += drawn.getGlyph(glyph).getCharacter();
    return label.getText().endsWith(end);
}

} // namespace iconsequence::test
