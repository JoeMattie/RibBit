#pragma once

#include "../sound/UntilHeard.h"
#include "pedals/GlassDelay.h"
#include "pedals/SwingForTheEye.h"

namespace iconsequence::mixer {

// How the echoes of each delay light up on its pedal, each at the moment one hears it.
//
// It knows for some seconds what went into the delays. An echo after six steps shines like the sound of six steps ago.
// As with HitsForTheEye, the hits of a quiet track can be seen as well, and nothing flashes: what is too fast for the
// eye shines on. What Duck holds back at that moment does not shine.
class EchoesForTheEye {
public:
    using Clock = LiveEngine::Clock;

    // Call this for each picture. `workedOut` comes from LiveEngine::takeIntoDelays(), and the time that the sound
    // takes to the ears from HeardPlayhead.
    void follow(const LoudnessIntoDelays& workedOut, Clock::time_point now, double delaySeconds);
    void forget(); // For when nothing rings any more, or when another song has come into view.

    // For the delay in this place, as in filaments().
    EchoLights lightsOf(size_t place, const Delay&, double secondsOfStep) const;
    // Whether one of these lights is on, or will still come on.
    bool goesOn(size_t place, const Delay&, double secondsOfStep) const;
    // The share of what one hears now that Duck takes away from the delay in this place.
    float heldBackIn(size_t place) const { return looks.empty() ? 0 : looks.back().sound.heldBack[place]; }

private:
    struct Look {
        Clock::time_point at;
        LoudnessIntoDelays sound; // On each side, how much of a hit was heard since the look before, from 0 to 1.
    };

    float lightAgo(size_t place, bool isLeft, bool isPingPong, double seconds) const;

    UntilHeard<LoudnessIntoDelays> waiting;
    std::deque<Look> looks; // The oldest first.
    std::array<UsualLoudness, allEffectPlaceCount> usual;
    Clock::time_point lastPicture{};
};

} // namespace iconsequence::mixer
