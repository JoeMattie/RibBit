#include "LineMotion.h"

namespace iconsequence {

namespace {
// All in seconds.
constexpr double longestWithoutBlock = 0.1;
constexpr double crossingsKeptFor = 1.0;

constexpr double fastestCatchingUp = 2.0; // Times the speed of the sound.

double secondsBetween(LineMotion::Clock::time_point from, LineMotion::Clock::time_point to)
{
    return std::chrono::duration<double>(to - from).count();
}

bool isInSameRound(const StepCrossing& a, const StepCrossing& b)
{
    return a.run == b.run && a.position.place == b.position.place;
}

// Whether the line, which is here, would have to go back for this crossing. After a turn, it goes on from where it is.
bool wouldJumpBack(double shown, const StepCrossing& last, const StepCrossing& next, double time)
{
    if (last.direction != next.direction)
        return true;
    const auto ahead = shown - next.placeAt(time);
    return (next.direction == PlayDirection::forwards ? ahead : -ahead) > 0;
}
} // namespace

void LineMotion::update(LiveEngine& engine, Clock::time_point now, double delaySeconds)
{
    const auto sound = engine.soundClock();
    const auto onGrid =
        now + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(delaySeconds));
    while (const auto crossing = engine.nextStepCrossing(reader))
        add(inView, *crossing, onGrid);
    while (const auto crossing = engine.nextStepCrossingInBackground(reader))
        add(inBackground, *crossing, onGrid);
    if (sound.secondsMade > 0)
        followClock(sound, now, delaySeconds);
    for (Crossings* crossings : {&inView, &inBackground})
        while (crossings->size() > 1 && (*crossings)[1].start < heardUntil - crossingsKeptFor)
            crossings->pop_front();
}

void LineMotion::add(Crossings& crossings, StepCrossing crossing, Clock::time_point onGrid) const
{
    // When a block is late, the line may have passed the place where the tempo or the direction changed. It goes on
    // from where it is.
    const auto isRestOfStep =
        !crossings.empty() && crossings.back().run == crossing.run && crossing.start < crossings.back().end;
    if (isRestOfStep && crossing.start < heardUntil) {
        const auto shown = crossings.back().placeAt(heardUntil);
        if (wouldJumpBack(shown, crossings.back(), crossing, heardUntil)) {
            crossing.from = shown;
            crossing.start = heardUntil;
        }
    }
    if (!crossings.empty())
        onGrid = std::max(onGrid, crossings.back().onGrid);
    crossings.push_back({crossing, onGrid});
}

void LineMotion::followClock(const SoundClock& sound, Clock::time_point now, double delaySeconds)
{
    const auto isFirst = !clock.isKnown();
    clock.follow(sound);

    // What comes after the newest step is not known yet, so the line waits at its end.
    auto end = clock.secondsMade() + longestWithoutBlock;
    if (const auto* newest = newestVisit(); newest && newest->end >= clock.secondsMade())
        end = std::min(end, newest->end);

    const auto wanted = std::min(clock.secondsAt(now) - delaySeconds, end);
    const auto furthest = heardUntil + fastestCatchingUp * secondsBetween(lastUpdate, now);
    heardUntil = isFirst ? wanted : juce::jlimit(heardUntil, std::max(heardUntil, furthest), wanted);
    lastUpdate = now;
}

// In the song that plays or has played last.
const LineMotion::Visit* LineMotion::newestVisit() const
{
    const Visit* newest = nullptr;
    for (const Crossings* crossings : {&inView, &inBackground})
        if (!crossings->empty() && (!newest || crossings->back().start > newest->start))
            newest = &crossings->back();
    return newest;
}

double LineMotion::stepsFromStart(const Crossings& crossings, const Playhead& heard, PlayDirection direction) const
{
    const auto* now = visitNow(crossings, heard);
    return now ? now->position.step + now->placeAt(heardUntil) : lineOfEntry(heard.position.step, direction);
}

LineMotion::Step LineMotion::stepNow(const Playhead& heard) const
{
    const auto* now = visitNow(inView, heard);
    if (!now)
        return {.number = heard.position.step};
    const double way = std::abs(now->to() - now->from);
    return {.number = now->position.step,
            .over = now->placeAt(heardUntil),
            .seconds = way > 0 ? (now->end - now->start) / way : 0};
}

const LineMotion::Visit* LineMotion::visitNow(const Crossings& crossings, const Playhead& heard) const
{
    const auto now = crossingNow(crossings, heard);
    const auto isKnown = now != crossings.end() && heardUntil <= now->end + longestWithoutBlock;
    return isKnown ? &*now : nullptr;
}

LineMotion::Crossings::const_iterator LineMotion::crossingNow(const Crossings& crossings, const Playhead& heard) const
{
    // Before the ears get to a new Play, `heard` does not know it yet. After that, what came before is over.
    std::uint64_t run = 0;
    for (const auto& crossing : crossings)
        if (crossing.run <= heard.command)
            run = std::max(run, crossing.run);

    // A short pattern may come round several times in here. `heard` means the visit that is on the grid about now.
    // When several came in the same block, the grid shows the last.
    const auto secondsOffGrid = [this, &crossings](Crossings::const_iterator visit) {
        const auto next = std::next(visit);
        const auto left = next == crossings.end() ? lastUpdate : next->onGrid;
        return std::max({secondsBetween(lastUpdate, visit->onGrid), secondsBetween(left, lastUpdate), 0.0});
    };
    auto now = crossings.end();
    for (auto visit = crossings.begin(); visit != crossings.end(); ++visit) {
        const auto isHeardStep = visit->run == run && visit->position == heard.position;
        if (isHeardStep && (now == crossings.end() || secondsOffGrid(visit) <= secondsOffGrid(now)))
            now = visit;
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
