#include "HeardSteps.h"
#include "HeardPlace.h"

#include <algorithm>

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

std::uint32_t HeardSteps::nearestTo(Time time, double delaySeconds) const
{
    if (latest.empty())
        return newestVisit + 1;
    const double heard = clock.secondsAt(time) - delaySeconds;
    const auto next = std::ranges::upper_bound(latest, heard, {}, &Step::start);
    if (next == latest.begin())
        return next->visit.number;
    const Step& now = *std::prev(next);
    const bool isNewest = next == latest.end();
    const double nextStart = isNewest ? now.end : next->start;
    if (heard - now.start < nextStart - heard)
        return now.visit.number;
    return isNewest ? now.visit.number + 1 : next->visit.number;
}

} // namespace iconsequence
