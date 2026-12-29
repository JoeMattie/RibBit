#pragma once

#include <algorithm>

namespace iconsequence::mixer {

// How far a picture may go up and down when it does so this many times in a second, from 0 for not at all to 1. Up to 2
// times it goes all the way. Then it goes less and less, and from 3 times on it stays up, because faster flashing is bad
// for the eyes, and for some people dangerous.
inline double swingFor(double timesPerSecond)
{
    constexpr double fullUpTo = 2, noneFrom = 3;
    return std::clamp((noneFrom - timesPerSecond) / (noneFrom - fullUpTo), 0.0, 1.0);
}

} // namespace iconsequence::mixer
