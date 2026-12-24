#pragma once

#include <algorithm>

namespace iconsequence {

// Adds up a count that starts again with every device.
class RunningTotal {
public:
    void update(int countNow)
    {
        total += std::max(0, countNow - lastCount);
        lastCount = std::max(lastCount, countNow);
    }
    void startAgainFrom(int countNow) { lastCount = countNow; }
    void reset() { total = 0; }
    int value() const { return total; }

private:
    int total = 0;
    int lastCount = 0;
};

// How often the sound came too late, from whoever can tell. -1 means that the system or the device keeps
// no count. The system's stands alone, because it has the late blocks in it.
inline int combinedDropouts(int bySystem, int byDevice, int lateBlocks)
{
    return bySystem >= 0 ? bySystem : std::max(0, byDevice) + lateBlocks;
}

// Adds up the dropouts of each output that SoundOutput plays on. Once the system counts on an output,
// its count stands in for the estimate, because it has the late blocks in it.
class DropoutCounter {
public:
    // A reading of the output in use. -1 means that a counter keeps no count. bySystemOnOutput is the
    // system's count of the output it follows, playing or not.
    void update(int bySystemNow, int bySystemOnOutput, int byDevice, int lateBlocks);

    // The next output starts its counts again from these.
    void startAgain(int bySystemNow, int byDevice, int lateBlocks);

    void reset() { total.reset(); }
    int value() const { return total.value(); }

private:
    RunningTotal total;
    bool systemHasCounted = false;
};

inline void DropoutCounter::update(int bySystemNow, int bySystemOnOutput, int byDevice, int lateBlocks)
{
    const auto bySystem = bySystemNow >= 0 || !systemHasCounted ? bySystemNow : bySystemOnOutput;
    if (bySystem >= 0 || !systemHasCounted)
        total.update(combinedDropouts(bySystem, byDevice, lateBlocks));
    systemHasCounted = systemHasCounted || bySystem >= 0;
}

inline void DropoutCounter::startAgain(int bySystemNow, int byDevice, int lateBlocks)
{
    systemHasCounted = bySystemNow >= 0;
    total.startAgainFrom(combinedDropouts(bySystemNow, byDevice, lateBlocks));
}

} // namespace iconsequence
