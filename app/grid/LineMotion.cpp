#include "LineMotion.h"
#include "HeardPlayhead.h"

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
} // namespace

void LineMotion::update(LiveEngine& engine, Clock::time_point now, double deviceDelaySeconds)
{
    const auto sound = engine.soundClock();
    while (const auto crossing = engine.nextStepCrossing())
        add(*crossing);
    if (sound.secondsMade > 0)
        followClock(sound, now, juce::jlimit(0.0, longestBelievableDelay, deviceDelaySeconds));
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

void LineMotion::followClock(const SoundClock& sound, Clock::time_point now, double deviceDelaySeconds)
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

    const auto wanted = std::min(secondsBetween(soundBegan, now) - deviceDelaySeconds, end);
    const auto furthest = heardUntil + fastestCatchingUp * secondsBetween(lastUpdate, now);
    heardUntil = isFirst ? wanted : juce::jlimit(heardUntil, std::max(heardUntil, furthest), wanted);
    lastUpdate = now;
}

double LineMotion::stepsFromStart(const Playhead& heard) const
{
    // Before the ears get to a new Play, `heard` does not know it yet. After that, what came before is over.
    std::uint64_t run = 0;
    for (const auto& crossing : crossings)
        if (crossing.run <= heard.command)
            run = std::max(run, crossing.run);

    const StepCrossing* now = nullptr;
    for (const auto& crossing : crossings) {
        if (crossing.run != run || !isInSamePattern(crossing.position, heard.position))
            continue;
        if (!now || crossing.start <= heardUntil)
            now = &crossing;
    }
    const auto isKnown = now && heardUntil <= now->end + longestWithoutBlock;
    return isKnown ? now->position.step + now->placeAt(heardUntil) : heard.position.step;
}

} // namespace iconsequence
