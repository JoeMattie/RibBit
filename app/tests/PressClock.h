#pragma once

#include "Messages.h"
#include "controls/DeliberatePress.h"

namespace iconsequence::test {

// A clock for DeliberatePress that moves only when the test says so. The whole program shares it, so JUCE's comes back,
// also after a failure.
class PressClock {
public:
    PressClock()
    {
        DeliberatePress::millisecondsNow = [] { return now; };
    }
    ~PressClock() { DeliberatePress::millisecondsNow = before; }

    PressClock(const PressClock&) = delete;
    PressClock& operator=(const PressClock&) = delete;

    void wait(int milliseconds)
    {
        now += milliseconds;
        deliverMessages();
    }

private:
    static inline double now = 0;
    double (*const before)() = DeliberatePress::millisecondsNow;
};

} // namespace iconsequence::test
