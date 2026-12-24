#include "LineMotion.h"

#include <cmath>

namespace iconsequence {

namespace {
// All in seconds.
constexpr double averagedOver = 1.0;
constexpr double clearlyMoved = 0.2; // The sound was interrupted, so averaging would only take longer.
constexpr double longestWithoutBlock = 0.1;
constexpr double crossingsKeptFor = 1.0;

constexpr double fastestCatchingUp = 2.0; // Times the speed of the sound.

double secondsBetween(LineMotion::Clock::time_point from, LineMotion::Clock::time_point to)
{
    return std::chrono::duration<double>(to - from).count();
}

bool isInSamePattern(const PlayPosition& a, const PlayPosition& b)
{
    return a.pattern == b.pattern && a.orderIndex == b.orderIndex;
}

bool isInSameRound(const StepCrossing& a, const StepCrossing& b)
{
    return a.run == b.run && isInSamePattern(a.position, b.position);
}

double secondsAway(const StepCrossing& crossing, double time)
{
    return std::max({crossing.start - time, time - crossing.end, 0.0});
}
} // namespace

void LineMotion::update(LiveEngine& engine, Clock::time_point now, double delaySeconds)
{
    const auto sound = engine.soundClock();
    while (const auto crossing = engine.nextStepCrossing())
        add(*crossing);
    if (sound.secondsMade > 0)
        followClock(sound, now, delaySeconds);
    while (crossings.size() > 1 && crossings[1].start < heardUntil - crossingsKeptFor)
        crossings.pop_front();
}

void LineMotion::add(StepCrossing crossing)
{
    // When a block is late, the line may have passed the place where the tempo changed. It goes on from where it is.
    const auto isRestOfStep =
        !crossings.empty() && crossings.back().run == crossing.run && crossing.start < crossings.back().end;
    if (isRestOfStep && crossing.start < heardUntil) {
        const auto shown = crossings.back().placeAt(heardUntil);
        if (shown > crossing.placeAt(heardUntil)) {
            crossing.from = shown;
            crossing.start = heardUntil;
        }
    }
    crossings.push_back(crossing);
}

void LineMotion::followClock(const SoundClock& sound, Clock::time_point now, double delaySeconds)
{
    const auto isFirst = juce::exactlyEqual(secondsMade, 0.0);
    if (const auto newSound = sound.secondsMade - secondsMade; newSound > 0) {
        const auto late = secondsBetween(soundBegan, sound.began);
        const auto weight = isFirst || std::abs(late) > clearlyMoved ? 1.0 : 1.0 - std::exp(-newSound / averagedOver);
        soundBegan += std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(late * weight));
        secondsMade = sound.secondsMade;
    }

    // What comes after the newest step is not known yet, so the line waits at its end.
    auto end = secondsMade + longestWithoutBlock;
    if (!crossings.empty() && crossings.back().end >= secondsMade)
        end = std::min(end, crossings.back().end);

    const auto wanted = std::min(secondsBetween(soundBegan, now) - delaySeconds, end);
    const auto furthest = heardUntil + fastestCatchingUp * secondsBetween(lastUpdate, now);
    heardUntil = isFirst ? wanted : juce::jlimit(heardUntil, std::max(heardUntil, furthest), wanted);
    lastUpdate = now;
}

double LineMotion::stepsFromStart(const Playhead& heard) const
{
    const auto now = crossingNow(heard);
    const auto isKnown = now != crossings.end() && heardUntil <= now->end + longestWithoutBlock;
    return isKnown ? now->position.step + now->placeAt(heardUntil) : heard.position.step;
}

LineMotion::Crossings::const_iterator LineMotion::crossingNow(const Playhead& heard) const
{
    // Before the ears get to a new Play, `heard` does not know it yet. After that, what came before is over.
    std::uint64_t run = 0;
    for (const auto& crossing : crossings)
        if (crossing.run <= heard.command)
            run = std::max(run, crossing.run);

    // A short pattern may come round several times in here. `heard` is in the round that plays its step about now.
    auto now = crossings.end();
    for (auto crossing = crossings.begin(); crossing != crossings.end(); ++crossing) {
        const auto isHeardStep = crossing->run == run && crossing->position == heard.position;
        const auto isNearest =
            now == crossings.end() || secondsAway(*crossing, heardUntil) < secondsAway(*now, heardUntil);
        if (isHeardStep && isNearest)
            now = crossing;
    }
    if (now == crossings.end())
        return now;

    while (now->start > heardUntil && now != crossings.begin() && isInSameRound(*std::prev(now), *now))
        --now;
    for (auto next = std::next(now); next != crossings.end() && next->start <= heardUntil; ++next) {
        if (!isInSameRound(*now, *next))
            break;
        now = next;
    }
    return now;
}

} // namespace iconsequence
