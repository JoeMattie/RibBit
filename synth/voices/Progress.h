#pragma once

#include "synth/voices/Ramp.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

/// Something that runs on by the same amount with every sample, at a speed that may change between ticks.
/// It counts from the start of the note and never loses a fraction, so it stays in time however long.
class Progress {
public:
    void start() { done = 0; }
    void setSpeed(double perSample) { speed = perSample; }

    /// Goes back with a negative number, when a tick ends before its time.
    void move(int frames) { done += frames * speed; }

    double now() const { return done; }
    double after(double frames) const { return done + frames * speed; }

    /// How long the next tick may be so that `target` is reached on the first sample after it.
    int framesUntil(double target) const { return tickOf(std::ceil((target - done) / speed - roundingError)); }

    /// The same without going past `target`, unless it lies between this sample and the next.
    int wholeFramesUntil(double target) const { return tickOf(std::floor((target - done) / speed + roundingError)); }

    /// The whole number that was passed last.
    double passed() const { return std::floor(done + roundingError); }

private:
    static int tickOf(double frames)
    {
        return static_cast<int>(std::clamp(frames, 1.0, static_cast<double>(longestTick)));
    }

    static constexpr double roundingError = 1e-6; ///< In samples or whole rounds. Too little to hear.
    double done = 0;
    double speed = 0;
};

} // namespace iconsequence
