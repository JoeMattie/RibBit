#pragma once

#include "core/model/Pattern.h"

namespace iconsequence {

/// The pitch and loudness that the notes ask for. A glide note moves both in a straight line, the pitch
/// in Hz, over a number of steps.
class Glide {
public:
    void jumpTo(const Note& note);

    /// Starts from wherever the last slide has got to.
    void slideTo(const Note& note);

    /// Moves on, or back, by a share of the whole slide, where 1 is all of it.
    void move(double share) { progress += share; }

    /// The share of the slide that is still to come. 0 or less when it is over.
    double left() const { return 1 - progress; }

    double hertz() const;
    double loudness() const; ///< From 0 to 1.

private:
    double hertzFrom = 0;
    double hertzTo = 0;
    double loudnessFrom = 0;
    double loudnessTo = 0;
    double progress = 1; ///< Goes on past 1, so that it can always be moved back.
};

} // namespace iconsequence
