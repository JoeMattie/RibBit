#include "HeardSquash.h"

namespace iconsequence::mixer {

bool HeardSquash::update(const SquashOfPlaces& workedOut, Clock::time_point now, double delaySeconds)
{
    waiting.add(workedOut, now, delaySeconds);
    auto heard = waiting.next(now);
    if (!heard)
        return false; // Nothing newer is heard yet, and the squashing goes on.
    while (const auto next = waiting.next(now))
        for (size_t place = 0; place < heard->size(); ++place)
            (*heard)[place] = std::max((*heard)[place], (*next)[place]);
    return std::exchange(shown, *heard) != *heard;
}

void HeardSquash::clear()
{
    waiting = {};
    shown = {};
}

} // namespace iconsequence::mixer
