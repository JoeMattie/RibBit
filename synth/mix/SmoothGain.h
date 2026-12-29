#pragma once

#include "synth/mix/HeardValue.h"

#include <algorithm>

namespace iconsequence {

/// A gain that takes a moment to reach a new value, because a jump would click.
class SmoothGain {
public:
    void jumpTo(float target)
    {
        current = aim = target;
        framesLeft = 0;
    }

    /// Starts from wherever it has got to. Does nothing when it is on its way there already.
    void moveTo(float target, int frames)
    {
        if (target != aim)
            setOut(target, frames);
    }

    /// Goes along with something that moves on in small pieces. Unlike with moveTo(), a jump that has just begun still
    /// arrives when it would have.
    void followTo(float target, int frames)
    {
        if (target != aim)
            setOut(target, std::max(framesLeft, frames));
    }

    /// Goes along with a setting that slides, and takes `frames` for any other change of it.
    void follow(HeardValue wanted, int frames)
    {
        if (wanted.slides)
            followTo(wanted.now, framesPerSlide);
        else
            moveTo(wanted.now, frames);
    }

    /// All of it is this much lower from now on, also where it is going.
    void turnDown(float by)
    {
        current *= by;
        aim *= by;
        step *= by;
    }

    /// Is at once where it was going.
    void arrive() { jumpTo(aim); }

    float now() const { return current; }
    float target() const { return aim; }
    bool isStill() const { return framesLeft == 0; }
    int framesToGo() const { return framesLeft; }

    float next()
    {
        if (framesLeft > 0)
            current = --framesLeft == 0 ? aim : current + step;
        return current;
    }

private:
    void setOut(float target, int frames)
    {
        aim = target;
        framesLeft = frames;
        step = (target - current) / static_cast<float>(frames);
    }

    float current = 0;
    float aim = 0;
    float step = 0;
    int framesLeft = 0;
};

} // namespace iconsequence
