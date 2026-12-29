#pragma once

#include <cstddef>

namespace iconsequence {

// The limits of docs/spec/saving-and-export.md. A song that keeps to them can always be opened again.

/// Of a whole file, in bytes, for reading and for writing.
inline constexpr std::size_t largestFile = 128 * 1024 * 1024;

/// Of a file that is read. A name counts as a value, too, and the JSON library takes 16 bytes for each. The largest
/// song has fewer than 17 million of them, so only a file made to use up memory can have more than this.
inline constexpr std::size_t mostValues = 18'000'000;

/// Lists and objects inside each other. The whole file is level 1.
inline constexpr int deepestLevel = 32;

/// How many bytes of a song file the settings and choices that this app does not know may take, for each
/// instrument. This counts by how much the file would be shorter without them.
inline constexpr std::size_t mostUnknownBytes = 256 * 1024;

/// The same for the changes in the automation notes of a whole song that this app does not know. A newer app may have
/// other controls in all of the changes that a song can hold, so this is much more than one name for each of them.
inline constexpr std::size_t mostUnknownAutomationBytes = 6 * 1024 * 1024;

/// Of the text for the state of a kept sound, in characters. The one that this app writes has less than 40.
inline constexpr int longestSoundState = 64;

} // namespace iconsequence
