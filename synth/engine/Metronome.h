#pragma once

#include "core/playback/Sequencer.h"

#include <cstdint>
#include <span>
#include <vector>

namespace iconsequence {

/// The click of METRO: one on steps 1, 5, 9 and so on of each column, and a little higher on step 1. It is worked out,
/// so there is no sample. Safe on the sound thread, except for the constructor, which allocates memory.
class Metronome {
public:
    /// A part of a block never has more than `mostFrames`.
    Metronome(double sampleRate, int mostFrames);

    /// Off at first. A click that sounds rings out.
    void setOn(bool shouldBeOn) { on = shouldBeOn; }
    bool isOn() const { return on; }
    /// Whether no click sounds now.
    bool isSilent() const { return level == 0; }

    // The song player calls these around every part of a block, as it does with those of StepTimes. No more than one
    // step may start in a part, besides one that starts with it.

    /// Before the part is worked out, when play, stop and changes to the song have taken effect.
    void beforePart(const Sequencer&, const Song&) noexcept;
    /// The sound of the click in this part, for both sides. Empty while there is none. Valid until the next part.
    std::span<const float> afterPart(const Sequencer&, int frameCount) noexcept;

private:
    void hearStep(const Sequencer&, int frame) noexcept;
    void ringUntil(int frame) noexcept;

    double sampleRate;
    float fading; ///< From one sample to the next.
    bool on = false;

    std::uint32_t stepsHeard = 0; ///< As Sequencer::stepsStarted() counts.
    std::int64_t nextStep = 0;    ///< Where in the part the step ends that plays at its start.

    float level = 0;  ///< Of the click that sounds. 0 when there is none.
    float last = 0;   ///< The sample before the next one.
    float offset = 0; ///< Lets a click begin where the one that it cuts off was, so that the sound does not jump.
    double turns = 0;
    double turnsPerFrame = 0;

    std::vector<float> samples; ///< Of this part.
    int framesMade = 0;
    bool isHeard = false; ///< In this part.
};

} // namespace iconsequence
