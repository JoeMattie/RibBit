#pragma once

#include "core/model/Song.h"

#include <cstddef>
#include <string>
#include <vector>

namespace iconsequence {

/// What a sound file says about the song, with the texts as UTF-8. What is empty is left out.
struct SongTags {
    std::string title;
    std::string author;
    std::vector<std::byte> cover = {}; ///< Its picture as a JPEG file. Only an MP3 file takes it.
};

inline SongTags tagsOf(const Song& song)
{
    return {.title = song.name, .author = song.author};
}

} // namespace iconsequence
