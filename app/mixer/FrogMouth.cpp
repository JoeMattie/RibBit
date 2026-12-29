#include "FrogMouth.h"

namespace iconsequence::mixer {

namespace {
using namespace std::chrono_literals;
constexpr auto shortestOpen = 150ms; // Three pictures.
constexpr auto betweenOpenings = 334ms;
constexpr auto untilNextFastBeat = 400ms; // A little more, because no beat comes exactly with a picture.
constexpr auto withinOneBeat = 100ms;     // One drum can rise through two pictures.
constexpr float riseOfBeat = 4;           // In decibels, as all of these.
constexpr float besideLoudest = 9;
constexpr float softestBeat = -45;
constexpr float forgottenPerSecond = 3;
} // namespace

bool FrogMouth::update(float loudest, Clock::time_point now)
{
    if (isBeat(loudest, now)) {
        const bool isFast = lastBeat && now - *lastBeat < betweenOpenings;
        staysUntil = now + (isFast ? untilNextFastBeat : shortestOpen);
        lastBeat = now;
    }
    if (isOpen)
        isOpen = now < std::max(staysUntil, *lastOpening + shortestOpen);
    else if (now < staysUntil && (!lastOpening || now - *lastOpening >= betweenOpenings)) {
        isOpen = true;
        lastOpening = now;
    }
    return isOpen;
}

bool FrogMouth::isBeat(float loudest, Clock::time_point now)
{
    const auto seconds = std::chrono::duration<float>(now - std::exchange(lastUpdate, now).value_or(now)).count();
    loudestLately = std::max(loudest, loudestLately - forgottenPerSecond * seconds);
    const bool rises = loudest - std::exchange(before, loudest) >= riseOfBeat;
    const bool isLoud = loudest >= std::max(softestBeat, loudestLately - besideLoudest);
    return rises && isLoud && (!lastBeat || now - *lastBeat > withinOneBeat);
}

} // namespace iconsequence::mixer
