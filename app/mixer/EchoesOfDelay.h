#pragma once

#include "core/model/Effects.h"

#include <cmath>

namespace iconsequence::mixer {

// One of the echoes that the tube on the pedal and the large view of a delay show.
struct EchoOfDelay {
    double steps; // So long after the sound it comes.
    int number;   // Each is quieter than the one before it, and the first one, 1, is as loud as Volume.
};

// They count from 1 on each side. With Ping-pong, an echo is on the other side than the one before it, and the first
// one is on the left.
inline EchoOfDelay echoOf(const Delay& delay, bool isLeft, int count)
{
    if (!delay.pingPong)
        return {(isLeft ? delay.left : delay.right).of(count), count};
    const int onRight = isLeft ? count - 1 : count; // So many of the way there are on the right side.
    return {delay.left.of(count) + delay.right.of(onRight), count + onRight};
}

// How loud it is beside the first one.
inline float shareOfFirst(const Delay& delay, int number)
{
    return std::pow(static_cast<float>(delay.repeats.value()) / 100, static_cast<float>(number - 1));
}

} // namespace iconsequence::mixer
