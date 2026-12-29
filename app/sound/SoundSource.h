#pragma once

#include <chrono>

namespace iconsequence {

// Whatever makes the sound that a SoundOutput plays.
class SoundSource {
public:
    using Clock = std::chrono::steady_clock;

    virtual ~SoundSource() = default;

    // Called while no sound is running: before the first block, and again after every change of
    // device. A source that was playing should carry on from where it was.
    virtual void prepare(double sampleRate, int mostFrames) = 0;

    // The sound thread. Must not allocate, lock, wait, read files or log.
    // `askedFor` is when the device asked for this block. When it gets the block in pieces, each piece counts as
    // asked for later than the one before, by the length of that one.
    virtual void process(float* left, float* right, int frameCount, Clock::time_point askedFor) noexcept = 0;

    // How many samples late the source plays everything, on top of the delay of the device. It may change with
    // prepare(), and with a song or an effect. From any thread.
    virtual int delayFrames() const { return 0; }
};

} // namespace iconsequence
