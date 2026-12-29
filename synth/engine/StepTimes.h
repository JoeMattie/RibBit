#pragma once

#include "core/playback/Sequencer.h"
#include "synth/engine/CommandQueue.h"
#include "synth/engine/KeptSound.h"

#include <cstdint>
#include <optional>

namespace iconsequence {

/// The way of the playhead across one step, at an even speed. When something, such as the tempo or the direction,
/// changes on the way, a second one follows for the rest of the step.
/// Times are seconds of sound, counted from the first sound that the engine ever made.
struct StepCrossing {
    PlayPosition position;
    /// Identity::tag() of the column, whether or not the song still has it.
    std::uint32_t column = 0;
    /// Counts the times that the playhead came to a step, one by one, as Sequencer::stepsStarted() does. The second
    /// crossing of a step belongs to the same visit.
    std::uint32_t visit = 0;
    PlayDirection direction = PlayDirection::forwards;
    double from = 0;  ///< Where in the step it sets out: 0 is the left edge of the step and 1 the right one.
    double start = 0; ///< When it sets out.
    double end = 0;   ///< When it reaches the edge where it leaves the step.
    /// Which Play it belongs to: the number of the last command when that began. See Playhead::command.
    std::uint64_t run = 0;
    /// Whether its sound is what was kept, and not its notes. See KeptSound.
    bool hasKeptSound = false;

    /// The edge where it leaves the step.
    double to() const { return direction == PlayDirection::forwards ? 1 : 0; }
    /// Where in the step the playhead is at this time. It waits at either end of its way.
    double placeAt(double time) const;
};

/// Notes when each step is played, to the sample, and passes it to the screen. Never allocates or locks.
///
/// When the screen does not look for many seconds, the steps after that are lost. When it looks again, it gets
/// the rest of the step that plays then.
class StepTimes {
public:
    /// While nothing plays: goes on counting at this sample rate, from the start of a step.
    void prepare(double newSampleRate);
    /// Goes on counting where another one is, so that both count the same sound. Before the first part.
    void countWith(const StepTimes& other) noexcept;
    /// It learns the same as the screen, and knows the song by this number. Before the first part. Null for nothing.
    void tell(KeptSound* listener, int numberOfSong) noexcept;

    // The sound thread calls these around every part of a block. The song is the one it plays. No more than one
    // step may start in a part, besides one that starts with it.

    /// Before the part is worked out, when play, stop and changes to the song have taken effect.
    void beforePart(
        const Sequencer&, const Song&, std::uint64_t lastCommand, bool playsKeptSound = false) noexcept;
    void afterPart(const Sequencer&, const Song&, int frameCount) noexcept;
    /// In place of both, for sound in which nothing plays.
    void pass(int frameCount) noexcept { framesMade += frameCount; }

    /// Sound thread. How much sound was made so far.
    double secondsMade() const { return secondsAt(framesMade); }

    /// Screen's thread. Every crossing, one by one, in the order they are played.
    std::optional<StepCrossing> next() { return crossings.pop(); }

private:
    void noteStep(const Sequencer&, std::int64_t startFrame, std::int64_t endFrame) noexcept;
    void noteChange(const Sequencer&, std::int64_t endFrame) noexcept;
    void send() noexcept;
    void tellKeptSound(std::int64_t startFrame, bool startsAnew) noexcept;
    void leaveStep(std::int64_t frame) noexcept;
    double secondsAt(std::int64_t frame) const { return secondsBefore + static_cast<double>(frame) / sampleRate; }

    static constexpr std::size_t mostWaiting = 512;

    double sampleRate = 44100;
    double secondsBefore = 0; // Of sound at earlier sample rates.
    std::int64_t framesMade = 0;

    bool isInStep = false;
    std::int64_t stepEnd = 0;
    bool wasSent = true; // False when there was no room for the newest crossing.
    StepCrossing current;
    KeptSound* kept = nullptr;
    int song = 0;
    CommandQueue<StepCrossing, mostWaiting> crossings;
};

} // namespace iconsequence
