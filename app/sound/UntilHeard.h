#pragma once

#include "synth/engine/LiveEngine.h"

#include <algorithm>
#include <chrono>
#include <deque>
#include <optional>
#include <utility>

namespace iconsequence {

// Holds back what the engine has worked out until it is heard, so that the screen and the ears agree.
//
// The engine works out sound some time before the sound device plays it. That is around 10 ms for a good
// sound card and 200 ms or more for wireless headphones.
template <typename Value>
class UntilHeard {
public:
    using Clock = LiveEngine::Clock;

    // It was worked out now, and the sound takes this long to the ears.
    void add(Value value, Clock::time_point now, double delaySeconds)
    {
        auto heardAt = now + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(delaySeconds));
        // Everything stays in order when the delay shrinks, as when headphones are unplugged.
        if (!waiting.empty())
            heardAt = std::max(heardAt, waiting.back().heardAt);
        waiting.push_back({heardAt, std::move(value)});
    }

    // Takes out the oldest one, if it is heard by now.
    std::optional<Value> next(Clock::time_point now)
    {
        if (waiting.empty() || waiting.front().heardAt > now)
            return std::nullopt;
        std::optional<Value> value{std::move(waiting.front().value)};
        waiting.pop_front();
        return value;
    }

    // The one that was added last. Null when nothing waits.
    const Value* newest() const { return waiting.empty() ? nullptr : &waiting.back().value; }

private:
    struct Waiting {
        Clock::time_point heardAt;
        Value value;
    };

    std::deque<Waiting> waiting;
};

} // namespace iconsequence
