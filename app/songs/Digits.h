#pragma once

#include <array>

namespace iconsequence::songs {

// The outlines of the ten digits, as tall as the numbers in the Pattern Grid.
struct DigitShapes {
    std::array<juce::Path, 10> outlines; // They begin at the left end of their base line.
    std::array<float, 10> widths;
    float ascent, height;
};

// Only the screen's thread may call this, because JUCE looks up typefaces in a store that is not safe for several
// threads, whenever it writes text.
DigitShapes digitShapes();

// Fills the number of a pattern on its chip, whatever the size of that is.
void fillNumber(juce::Graphics&, juce::Rectangle<float> chip, int number, const DigitShapes&);

} // namespace iconsequence::songs
