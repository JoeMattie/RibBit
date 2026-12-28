#pragma once

#include "../look/Palette.h"
#include "Digits.h"
#include "SongPictureLayout.h"
#include "core/model/Song.h"

namespace iconsequence::songs {

// The whole song as a square of chips. An empty place has a black chip, and what the song does not fill has the colour
// behind the picture, so no pixel is transparent. It takes all colours from the palette and keeps nothing, so that any
// thread may call it.
juce::Image songPicture(const Song&, const SongPictureLayout&, const DigitShapes&, const look::Palette&);

// The same for a picture file and for the cover of an MP3: always 936 x 936, as large and sharp as the SONG window has
// it on a sharp screen.
juce::Image songPictureForFile(const Song&, const DigitShapes&, const look::Palette&);

} // namespace iconsequence::songs
