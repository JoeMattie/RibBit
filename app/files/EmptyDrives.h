#pragma once

namespace iconsequence {

// When a program asks a card reader without a card, Windows puts up a window and wants a disk. After this, it only says
// no. Call it once, at the start.
#ifdef _WIN32
void keepEmptyDrivesQuiet();
#else
inline void keepEmptyDrivesQuiet() {}
#endif

} // namespace iconsequence
