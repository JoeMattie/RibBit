#pragma once

#include "../songs/SongPicture.h"

namespace iconsequence {

// The picture of the song as the cover of an MP3, as a JPEG file: the same one that Save picture writes. Any thread may
// call it. Empty when the song has no columns to show, or when the picture could not be made.
std::vector<std::byte> songCover(const Song&, const songs::DigitShapes&, const look::Palette&);

} // namespace iconsequence
