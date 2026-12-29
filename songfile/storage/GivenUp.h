#pragma once

#include "songfile/storage/Disk.h"

#include <cstddef>
#include <filesystem>
#include <map>
#include <optional>
#include <set>

namespace iconsequence {

/// The songs, sounds and presets that somebody has deleted, by what is in them. So the app does not offer their spare
/// copies, also not those from an older home folder. This is one small file in the app's private folder.
///
/// It only counts for home folders that nobody has used since then. Turns say this, as in UsedFolder: when somebody
/// goes back to an older folder that still has the song, it is not given up there.
class GivenUp {
public:
    enum class Why {
        missing, ///< Somebody has probably deleted it in Explorer, because most others are still in their folder.
        deleted  ///< In the app, or somebody did not want the copy. This is certain.
    };

    GivenUp(Disk& disk, std::filesystem::path file);

    /// Reads what every copy of the app has noted. False when that does not work just now. Then do nothing that depends
    /// on it.
    bool read();
    /// For a home folder with this turn.
    std::optional<Why> why(const Checksum& content, std::size_t turn) const;

    // Each is false when it could not be noted.
    /// The turn is the one of the home folder in which it was. Without a turn, it does not count for any.
    bool add(const std::set<Checksum>& contents, Why why, std::size_t turn);
    /// It is there again, so it is not given up any more.
    bool isBack(const Checksum& content);

private:
    struct Turns {
        std::size_t missing = 0;
        std::size_t deleted = 0;
    };

    Disk& disk;
    const std::filesystem::path file;
    std::map<Checksum, Turns> all;
};

} // namespace iconsequence
