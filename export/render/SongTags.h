#pragma once

#include "core/model/Song.h"

#include <string>

namespace iconsequence {

/// What a sound file says about the song, as UTF-8. Empty texts are left out.
struct SongTags {
    std::string title;
    std::string author;
};

inline SongTags tagsOf(const Song& song)
{
    return {.title = song.name, .author = song.author};
}

} // namespace iconsequence
