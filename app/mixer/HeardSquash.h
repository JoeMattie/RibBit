#pragma once

#include "../sound/UntilHeard.h"

namespace iconsequence::mixer {

// How much each compressor squashes at the moment that is heard, for every picture that shows it.
class HeardSquash {
public:
    using Clock = LiveEngine::Clock;

    // Call this whenever the pictures can be drawn again, also without new sound, because the last numbers wait until
    // they are heard. `workedOut` comes from LiveEngine::takeSquash(), and the delay from HeardPlayhead. Returns true
    // when a number has changed.
    bool update(const SquashOfPlaces& workedOut, Clock::time_point now, double delaySeconds);

    const SquashOfPlaces& decibels() const { return shown; }

    // For when another song has come into view, or nobody has looked for a while.
    void clear();

private:
    UntilHeard<SquashOfPlaces> waiting;
    SquashOfPlaces shown{};
};

// How far each band of each EQ reacts to its Threshold at the moment that is heard.
class HeardEqReactions {
public:
    using Clock = LiveEngine::Clock;

    bool update(const EqReactionsOfPlaces& workedOut, Clock::time_point now, double delaySeconds);
    const EqReactionsOfPlaces& reactions() const { return shown; }
    void clear();

private:
    UntilHeard<EqReactionsOfPlaces> waiting;
    EqReactionsOfPlaces shown{};
};

} // namespace iconsequence::mixer
