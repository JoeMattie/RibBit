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

bool HeardEqReactions::update(const EqReactionsOfPlaces& workedOut, Clock::time_point now, double delaySeconds)
{
    waiting.add(workedOut, now, delaySeconds);
    auto heard = waiting.next(now);
    if (!heard)
        return false;
    while (const auto next = waiting.next(now))
        for (size_t place = 0; place < heard->size(); ++place)
            for (size_t band = 0; band < (*heard)[place].size(); ++band)
                (*heard)[place][band] = std::max((*heard)[place][band], (*next)[place][band]);
    return std::exchange(shown, *heard) != *heard;
}

void HeardEqReactions::clear()
{
    waiting = {};
    shown = {};
}

} // namespace iconsequence::mixer
