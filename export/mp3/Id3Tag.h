#pragma once

#include "export/render/SongTags.h"

#include <cstddef>
#include <vector>

namespace iconsequence {

/// The title, the author and the cover for the start of an MP3 file, in the oldest form that holds every
/// alphabet and that Windows shows (ID3 version 2.3). Empty when the song has none of them.
std::vector<std::byte> makeId3Tag(const SongTags& tags);

} // namespace iconsequence
