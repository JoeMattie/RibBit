#pragma once

#include "synth/instruments/ControlTable.h"

#include <cstdint>
#include <limits>

namespace iconsequence {

/// How long a voice has been held, for the Length control. It counts whole samples, so a voice lets itself go
/// on the same one with every buffer size.
class HeldTime {
public:
    static constexpr std::int64_t forever = std::numeric_limits<std::int64_t>::max();

    void prepare(double newSampleRate) { sampleRate = newSampleRate; }

    /// The steps that have passed already are the part of a step by which rounding has moved the note.
    void start(double stepsPassed);

    /// The length of a step from here on. What was held before counts in the steps of that time.
    void setStepLength(double framesPerStep);

    void moveOn(int moreFrames);

    /// How many more samples these settings hold the voice. 0 when its time is over.
    std::int64_t framesLeft(const InstrumentSound& settings) const;

private:
    double sampleRate = 44100;
    double stepLength = 0;              ///< In samples.
    std::int64_t frames = 0;            ///< Since the note began.
    std::int64_t framesAtThisTempo = 0; ///< Since stepLength changed.
    double stepsBefore = 0;             ///< Up to then.
};

} // namespace iconsequence
