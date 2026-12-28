#pragma once

#include "../look/Palette.h"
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

// The whole song as a square of chips. An empty place has a black chip, and what the song does not fill has the colour
// behind the picture, so no pixel is transparent. It takes all colours from the palette and keeps nothing, so that any
// thread may call it.
juce::Image songPicture(const Song&, const SongPictureLayout&, const DigitShapes&, const look::Palette&);

// The same for a picture file and for the cover of an MP3: always 936 x 936, as large and sharp as the SONG window has
// it on a sharp screen.
juce::Image songPictureForFile(const Song&, const DigitShapes&, const look::Palette&);

} // namespace iconsequence::songs
