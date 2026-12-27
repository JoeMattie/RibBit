#pragma once

namespace iconsequence::test {

// Lets time go by for the app without waiting for it. JUCE's clock and std::chrono::steady_clock go forward, timers
// go off in their order, and messages arrive in between, as they would while somebody does nothing for so long.
//
// Only for what the app does by these clocks and by timers. Work on other threads, such as reading the disk, still
// takes real time, so wait for that until it is done.
void letTimeGoBy(int milliseconds);

// Really waits, and delivers the messages that come in the meantime. For the one test of each time limit that shows
// that the app keeps to it on a real clock, and for other threads.
void waitInRealTime(int milliseconds);

} // namespace iconsequence::test
