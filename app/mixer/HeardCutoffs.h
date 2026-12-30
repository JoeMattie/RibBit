#pragma once

#include "../sound/UntilHeard.h"

#include <optional>

namespace iconsequence::mixer {

// Whether the curve of this filter moves with Wobble and Follow. Nobody could follow waves that come more than 3 times
// in a second, and the curve would flash. So it stands still at Cutoff then.
bool swings(const TrackFilter&, double secondsOfStep);

// Where the cutoff of each filter stands at the moment that is heard, for the curves on its pedal and in its large
// view.
//
// It turns up at most 3 times in a second, and down no more often. A turn that comes sooner has to wait for its time.
class HeardCutoffs {
public:
    using Clock = LiveEngine::Clock;

    // Call this for each picture. `workedOut` comes from LiveEngine::cutoffsNow(), and the delay from HeardPlayhead.
    void update(const CutoffOfPlaces& workedOut, Clock::time_point now, double delaySeconds);
    void clear(); // For another song.

    std::optional<Cutoff> inPlace(size_t) const; // Empty where no filter is at work.

private:
    struct Swing {
        void follow(float next, Clock::time_point now);

        float hertz = 0;
        bool goesUp = false;
        std::optional<Clock::time_point> lastTurnUp, lastTurnDown;
    };

    UntilHeard<CutoffOfPlaces> waiting;
    std::array<Swing, allEffectPlaceCount> places;
};

} // namespace iconsequence::mixer
