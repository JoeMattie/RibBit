#pragma once

#include "SongPictureLayout.h"
#include "core/model/Song.h"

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

// The whole song as a square of chips. Every other place has a black chip, so the square is always full, and no pixel
// is transparent. It works out all colours itself and keeps nothing, so that any thread may call it.
juce::Image songPicture(const Song&, const SongPictureLayout&, const DigitShapes&);

} // namespace iconsequence::songs
