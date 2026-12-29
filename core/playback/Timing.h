#pragma once

#include "core/model/Values.h"

#include <cstdint>

namespace iconsequence {

/// Musical time is counted in whole ticks, so adding it up never loses anything. With 200 ticks to a
/// step, each percent of shuffle is exactly one tick. MIDI export can use 800 ticks to a beat.
inline constexpr int ticksPerStep = 200;

/// Ticks from the start of the pattern to a step, counted from 0. Every second step is late by the shuffle.
/// Pass the number of played steps to get the length of the pattern.
constexpr std::int64_t stepStartTick(int step, Shuffle shuffle)
{
    return std::int64_t{step} * ticksPerStep + (step % 2 == 0 ? 0 : shuffle.value());
}

/// Which way the playhead goes. Backwards, the grid is mirrored: a step begins at its right edge and ends at its left
/// one.
enum class PlayDirection { forwards, backwards };

/// The line of the grid where the playhead comes into a step, and the one where it leaves it. Line 0 is the left edge
/// of the pattern.
constexpr int lineOfEntry(int step, PlayDirection direction)
{
    return direction == PlayDirection::forwards ? step : step + 1;
}
constexpr int lineOfExit(int step, PlayDirection direction)
{
    return direction == PlayDirection::forwards ? step + 1 : step;
}

/// The same line in ticks from the start of the pattern.
constexpr std::int64_t tickOfEntry(int step, Shuffle shuffle, PlayDirection direction)
{
    return stepStartTick(lineOfEntry(step, direction), shuffle);
}

/// The exact place of a tick, in audio frames. Round it only when it is used.
/// It multiplies before it divides, so a tick that falls halfway between two frames is exact.
constexpr double exactFrame(double ticks, Tempo tempo, double sampleRate)
{
    constexpr int secondsPerMinute = 60;
    constexpr int stepsPerBeatCount = 4;
    return ticks * (sampleRate * secondsPerMinute) / (tempo.value() * stepsPerBeatCount * ticksPerStep);
}

constexpr double framesPerStep(Tempo tempo, double sampleRate)
{
    return exactFrame(ticksPerStep, tempo, sampleRate);
}

} // namespace iconsequence
