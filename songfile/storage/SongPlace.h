#pragma once

#include "songfile/storage/Disk.h"
#include "songfile/storage/FolderNote.h"

#include <filesystem>
#include <vector>

namespace iconsequence {

/// What has become of a song whose file was in the home folder of another copy of the app.
struct SongPlace {
    enum class Is {
        itsOwn,     ///< Its file is in none of the other home folders, so nothing changes.
        elsewhere,  ///< The file is in another home folder and has not come here.
        here,       ///< It has come here, as `file`.
        gone,       ///< The file is deleted, there or after it came here. So Save has to ask for a name.
        nobodyKnows ///< Something cannot be read just now. This is no answer, so look again later.
    };
    Is is = Is::itsOwn;
    std::filesystem::path file = {}; ///< Only for here. All links are followed, as the SongKeeper does it.
    bool isSame = false;             ///< Only for here. Nobody has changed it since it came.
};

/// The home folders of this copy of the app, and the one in Documents.
struct OwnHomes {
    HomeOfSongs forNewSongs; ///< Songs from others come into this one.
    std::vector<std::filesystem::path> all;
    std::filesystem::path inDocuments;
};

/// Looks for the song of this file, and changes nothing. Bringing over notes what each file is called here, so this
/// also finds one that somebody has changed since then. Call it on another thread than the screen's.
SongPlace placeOfSong(Disk& disk, const OwnHomes& homes, const std::filesystem::path& file);

} // namespace iconsequence
