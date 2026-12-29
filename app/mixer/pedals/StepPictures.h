#pragma once

#include "core/playback/Timing.h"

#include <optional>

namespace iconsequence::mixer {

// Which picture a small screen shows that moves with the steps of the song, as halfStepsAt() counts them. While the
// song stands still, the picture that was seen last stays, and Play goes on from it. It moves only when the playhead
// does.
//
// Two songs share one of these, because the other one takes over the step.
class StepPictures {
public:
    // For each look at the song, with the step of the playhead.
    void play(int step, int halfSteps, PlayDirection = PlayDirection::forwards);
    void stand(int step, PlayDirection = PlayDirection::forwards);

    // Empty as long as the song has not left its start.
    std::optional<int> seen() const { return picture; }

private:
    std::optional<int> picture;
    int lastStep = 0;
    bool isPlaying = false;
    bool waits = false; // For the song, because Play begins the step anew in which it was stopped.
};

} // namespace iconsequence::mixer
