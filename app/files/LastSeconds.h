#pragma once

#include <chrono>

namespace iconsequence {

// When the app closes, its window goes at once, and then it finishes its files. On a drive that is well, that takes a
// moment. One that does not answer would keep the app for ever, without a window. So the files get this long at most.
//
// To be cut off there is the same as a crash: a file that is being written is still the old one or already the new one.
inline constexpr std::chrono::seconds timeForLastFiles{10};

// Ends this program now. It waits for no thread, and cleans up nothing.
void endProcess();
// Does that when this time is over and the app has not ended by itself.
void endAtTheLatestIn(std::chrono::milliseconds = timeForLastFiles);

} // namespace iconsequence
