#pragma once

#include "Question.h"

namespace iconsequence {

// Something that waits for a drive. When that takes longer than a moment, the app has to say so.
class LongWait final : private juce::Timer {
public:
    std::function<void()> becameLong;

    void begin(questions::WaitsForDrive whatFor, int millisecondsUntilLong)
    {
        text = std::move(whatFor);
        isLong = false;
        startTimer(millisecondsUntilLong);
    }
    void end()
    {
        stopTimer();
        isLong = false;
    }
    // Null in the first moment, and when nothing waits.
    const questions::WaitsForDrive* toSay() const { return isLong ? &text : nullptr; }

private:
    void timerCallback() override
    {
        stopTimer();
        isLong = true;
        becameLong();
    }

    questions::WaitsForDrive text;
    bool isLong = false;
};

} // namespace iconsequence
