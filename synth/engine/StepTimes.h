#pragma once

#include "core/playback/Sequencer.h"
#include "synth/engine/CommandQueue.h"

#include <cstdint>
#include <optional>

namespace iconsequence {

/// The way of the playhead across one step, at an even speed. When something, such as the tempo, changes on the
/// way, a second one follows for the rest of the step.
/// Times are seconds of sound, counted from the first sound that the engine ever made.
struct StepCrossing {
    PlayPosition position;
    double from = 0;  ///< Where in the step it sets out: 0 is the start of the step and 1 its end.
    double start = 0; ///< When it sets out.
    double end = 0;   ///< When it reaches the end of the step.
    /// Which Play it belongs to: the number of the last command when that began. See Playhead::command.
    std::uint64_t run = 0;

    /// Where in the step the playhead is at this time. It waits at either end.
    double placeAt(double time) const;
};

/// Notes when each step is played, to the sample, and passes it to the screen. Never allocates or locks.
///
/// When the screen does not look for many seconds, the steps after that are lost until it does.
class StepTimes {
public:
    /// While nothing plays: goes on counting at this sample rate, from the start of a step.
    void prepare(double newSampleRate);

    // The sound thread calls these around every part of a block. The song is the one it plays.

    /// Before the part is worked out, when play, stop and changes to the song have taken effect.
    void beforePart(const Sequencer&, const Song&, std::uint64_t lastCommand) noexcept;
    void afterPart(const Sequencer&, const Song&, int frameCount) noexcept;

    /// Sound thread. How much sound was made so far.
    double secondsMade() const { return secondsAt(framesMade); }

    /// Screen's thread. Every crossing, one by one, in the order they are played.
    std::optional<StepCrossing> next() { return crossings.pop(); }

private:
    void noteStep(const Sequencer&, std::int64_t startFrame, std::int64_t endFrame) noexcept;
    void noteChange(const Sequencer&, std::int64_t endFrame) noexcept;
    void send() noexcept;
    double secondsAt(std::int64_t frame) const { return secondsBefore + static_cast<double>(frame) / sampleRate; }

    static constexpr std::size_t mostWaiting = 512;

    double sampleRate = 44100;
    double secondsBefore = 0; // Of sound at earlier sample rates.
    std::int64_t framesMade = 0;

    bool isInStep = false;
    std::uint32_t stepSeen = 0; // As Sequencer::stepsStarted() counts.
    std::int64_t stepEnd = 0;
    StepCrossing current;
    CommandQueue<StepCrossing, mostWaiting> crossings;
};

} // namespace iconsequence
