#include "HeardSteps.h"
#include "HeardPlace.h"

#include "core/playback/SongNames.h"
#include "core/playback/Timing.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

namespace {
/// Longer than any delay of the sound that the app believes, and than a key can be on its way.
constexpr double secondsKept = 4;
} // namespace

void HeardSteps::update(LiveEngine& engine, const std::vector<Column>& order, std::uint64_t playCommand)
{
    clock.follow(engine.soundClock());
    while (const auto crossing = engine.nextStepCrossing(StepReader::recording)) {
        newestVisit = crossing->visit;
        add(*crossing, order);
    }
    std::erase_if(latest, [&](const Step& step) {
        return step.run < playCommand || step.end < clock.secondsMade() - secondsKept;
    });
}

void HeardSteps::add(const StepCrossing& crossing, const std::vector<Column>& order)
{
    if (!latest.empty() && latest.back().visit.number == crossing.visit) {
        latest.back().end = crossing.end; // Something, such as the tempo, has changed on the way.
        return;
    }
    const auto column = identityAt(order, placeOfTag(order, crossing.column));
    latest.push_back({{crossing.visit, column, crossing.position.step}, crossing.start, crossing.end, crossing.run});
}

namespace {

RecordedStart coarseStart(const StepVisit& visit, double progress, int interval, const Song& song,
                          PlayDirection direction)
{
    const auto place = visit.column ? findPlace(song.order, *visit.column) : std::nullopt;
    if (!place)
        return {visit.number};
    const int length = playedStepCount(song, song.order.at(static_cast<std::size_t>(*place)));
    const int step = visit.step;
    const int lower = step - step % interval;
    const int upper = std::min(lower + interval, length);
    const auto tick = [&](int line) { return static_cast<double>(stepStartTick(line, song.shuffle)); };
    const bool backwards = direction == PlayDirection::backwards;
    const double position = std::lerp(tick(step), tick(step + 1), backwards ? 1 - progress : progress);
    const double middle = (tick(lower) + tick(upper)) / 2;
    const int ahead = backwards ? step + 1 - (position <= middle ? lower : upper)
                                : (position < middle ? lower : upper) - step;
    if (ahead < 0 && static_cast<std::uint32_t>(-ahead) >= visit.number)
        return {visit.number};
    return {static_cast<std::uint32_t>(static_cast<std::int64_t>(visit.number) + ahead)};
}

} // namespace

RecordedStart HeardSteps::nearestTo(Time time, double delaySeconds, RecSnap snap, const Song& song,
                                    PlayDirection direction) const
{
    if (latest.empty())
        return {newestVisit + 1};
    const double heard = clock.secondsAt(time) - delaySeconds;
    const auto next = std::ranges::upper_bound(latest, heard, {}, &Step::start);
    if (next == latest.begin())
        return {next->visit.number};
    const Step& now = *std::prev(next);
    const double end = next == latest.end() ? now.end : next->start;
    const auto following = next == latest.end() ? now.visit.number + 1 : next->visit.number;
    if (snap == RecSnap::one)
        return {heard - now.start < end - heard ? now.visit.number : following};

    const double progress = end > now.start ? std::min(1.0, (heard - now.start) / (end - now.start)) : 1.0;
    const auto interval = snapIntervals.at(static_cast<std::size_t>(snap));
    if (interval.steps > 1)
        return coarseStart(now.visit, progress, interval.steps, song, direction);

    const int count = interval.divisions;
    const auto part = static_cast<int>(std::round(progress * count));
    if (part == count)
        return {following};
    return {now.visit.number, NoteOffset{part * (24 / count)}};
}

} // namespace iconsequence
