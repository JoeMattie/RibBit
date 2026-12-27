#pragma once

#include "SongFiles.h"

namespace iconsequence {

// For a drive that takes long: after a moment it says so, and later it no longer expects an answer.
class DriveWait final : private juce::Timer {
public:
    std::function<void()> changed, gaveUp;

    void begin(const BrowsedDisk&, bool isQuiet = false); // A quiet one only says when it has given up.
    void end();
    bool isOn() const { return isTimerRunning() || says == Says::noAnswer; }
    juce::String text() const;

private:
    enum class Says { nothing, reading, noAnswer };

    void timerCallback() override;

    Says says = Says::nothing;
    int millisecondsMore = 0; // Until it gives up.
};

} // namespace iconsequence
