#pragma once

#include "core/model/Pattern.h"
#include "synth/voices/Progress.h"

namespace iconsequence {

/// The pitch and loudness that the notes ask for. A glide note moves both in a straight line, the pitch
/// in Hz, over a number of steps.
class Glide {
public:
    void jumpTo(const Note& note);

    /// Starts from wherever the last slide has got to.
    void slideTo(const Note& note);

    /// The share of the whole slide that a sample is.
    void setSpeed(double perSample) { slide.setSpeed(perSample); }
    void move(int frames) { slide.move(frames); }
    void takeBack(int frames) { slide.move(-frames); }

    /// How long the next tick may be so that the slide still ends on its exact sample.
    int framesUntilEnd() const;

    double hertz() const;
    double loudness() const; ///< From 0 to 1.

private:
    double progress() const;

    double hertzFrom = 0;
    double hertzTo = 0;
    double loudnessFrom = 0;
    double loudnessTo = 0;
    bool isSliding = false;
    Progress slide; ///< Goes on past 1, so that it can always be taken back.
};

} // namespace iconsequence
