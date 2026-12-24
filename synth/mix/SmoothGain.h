#pragma once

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
        if (target == aim)
            return;
        aim = target;
        framesLeft = frames;
        step = (target - current) / static_cast<float>(frames);
    }

    float now() const { return current; }

    float next()
    {
        if (framesLeft > 0)
            current = --framesLeft == 0 ? aim : current + step;
        return current;
    }

private:
    float current = 0;
    float aim = 0;
    float step = 0;
    int framesLeft = 0;
};

} // namespace iconsequence
