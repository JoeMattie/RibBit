#pragma once

#include <cstddef>

namespace iconsequence {

// The limits of docs/spec/saving-and-export.md. A song that keeps to them can always be opened again.

/// Of a whole file, in bytes, for reading and for writing.
inline constexpr std::size_t largestFile = 64 * 1024 * 1024;

/// Lists and objects inside each other. The whole file is level 1.
inline constexpr int deepestLevel = 32;

/// How many bytes of a song file the settings and choices that this app does not know may take, for each
/// instrument. This counts by how much the file would be shorter without them.
inline constexpr std::size_t mostUnknownBytes = 102'400;

} // namespace iconsequence
