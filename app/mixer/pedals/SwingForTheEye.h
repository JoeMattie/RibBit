#pragma once

#include <algorithm>

namespace iconsequence::mixer {

// How far a picture may go up and down when it does so this many times in a second, from 0 for not at all to 1. Up to 3
// times it goes all the way. Then it goes less and less, and from 6 times on it stays up, because faster flashing is bad
// for the eyes, and for some people dangerous.
inline double swingFor(double timesPerSecond)
{
    constexpr double fullUpTo = 3, noneFrom = 6;
    return std::clamp((noneFrom - timesPerSecond) / (noneFrom - fullUpTo), 0.0, 1.0);
}

} // namespace iconsequence::mixer
