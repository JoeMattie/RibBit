#pragma once

#include <cstddef>

namespace iconsequence {

/// How many maps this thread has made, copied or moved since the program began, of those with a MapCount beside them.
inline constinit thread_local std::size_t mapsMadeOnThisThread = 0;

/// Stands beside each std::map in a song, so that no test on a Mac overlooks one that is made on the sound thread. On
/// Windows, a std::map asks for memory when it is made, even an empty one, and when it is moved. On a Mac it does not.
/// allocationsOnThisThread() in the tests counts these, too.
struct MapCount {
    MapCount() noexcept { ++mapsMadeOnThisThread; }
    MapCount(const MapCount&) noexcept { ++mapsMadeOnThisThread; }
    MapCount& operator=(const MapCount&) = default;

    friend bool operator==(const MapCount&, const MapCount&) = default;
};

} // namespace iconsequence
