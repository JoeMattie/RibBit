#pragma once

#include <array>
#include <string_view>

namespace iconsequence::songs {

// The outlines of the digits and row letters, as tall as the numbers in the Pattern Grid.
struct DigitShapes {
    static constexpr std::string_view characters = "0123456789ABCD";
    std::array<juce::Path, characters.size()> outlines; // They begin at the left end of their base line.
    std::array<float, characters.size()> widths;
    float ascent, height;
};

// Only the screen's thread may call this, because JUCE looks up typefaces in a store that is not safe for several
// threads, whenever it writes text.
DigitShapes digitShapes();

// Fills the label of a pattern on its chip, whatever the size of that is.
void fillNumber(juce::Graphics&, juce::Rectangle<float> chip, const juce::String& label, const DigitShapes&);

} // namespace iconsequence::songs
