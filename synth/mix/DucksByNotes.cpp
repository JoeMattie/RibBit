#include "synth/mix/DucksByNotes.h"

#include "synth/mix/RoundsInSong.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace iconsequence {

namespace {

constexpr double earliestHalf = 0.1; // Of the release, until half of the sound is back at the lowest shape.

} // namespace

double wayBack(double share, double shape)
{
    const double x = std::clamp(share, 0.0, 1.0);
    const double halfAt = std::lerp(earliestHalf, 1 - earliestHalf, shape);
    return sCurve(x / ((1 / (1 - halfAt) - 2) * (1 - x) + 1));
}

void DucksByNotes::beginBlock(const Sidechains& sidechains, int track, double roundFrames)
{
    const SidechainNotes& notes = sidechains.notes;
    static_assert(SidechainNotes::mostAhead < std::numeric_limits<decltype(hadTheirs)>::digits);
    perFrame = 1 / roundFrames;
    late = sidechains.framesLate * perFrame;
    if (std::exchange(listensTo, track) != track) {
        hadTheirs = 0;
        waitingCount = 0;
    }
    const std::uint32_t stepsOn = notes.step - std::exchange(step, notes.step);
    hadTheirs = stepsOn < std::numeric_limits<decltype(hadTheirs)>::digits ? hadTheirs >> stepsOn : 0;

    const auto index = static_cast<std::size_t>(track - 1);
    if (notes.begin.test(index)) {
        if ((hadTheirs & 1) == 0)
            wait(now + notes.frame[index] * perFrame);
        hadTheirs &= ~std::uint64_t{1};
    }
    comingCount = comingTaken = 0;
    std::uint64_t bit = 1;
    for (const StepAhead& ahead : notes.ahead.first(std::min(notes.ahead.size(), coming.size()))) {
        if (!ahead.current)
            bit <<= 1;
        if (ahead.notes.test(index) && (hadTheirs & bit) == 0)
            coming[comingCount++] = {now + static_cast<double>(ahead.framesUntil + ahead.offsets[index]) * perFrame, bit};
    }
}

double DucksByNotes::next(const PumperDuck& duck, const PumperDuck* previous, double blend)
{
    if ((waitingCount > 0 || comingTaken < comingCount) && takeWhatIsDue(duck.shift)) {
        openBefore = previous != nullptr ? std::lerp(openness(*previous), openness(duck), blend) : openness(duck);
        since = 0;
    }
    const double open = previous != nullptr ? std::lerp(openness(*previous), openness(duck), blend) : openness(duck);
    now += perFrame;
    if (since) {
        const bool isOver = duck.customCurve != nullptr
            ? (*since >= 1.0 + shortestWay * perFrame)
            : (*since > duck.attack + duck.hold && open == 1);
        since = isOver ? std::nullopt : std::optional(*since + perFrame);
    }
    return open;
}

std::optional<double> DucksByNotes::shareOfRound(const PumperDuck& duck) const
{
    if (!since)
        return std::nullopt;
    if (duck.customCurve != nullptr)
        return *since < 1.0 ? std::optional(*since + duck.shift) : std::nullopt;
    return *since - std::max(duck.attack, shortestWay * perFrame) + duck.shift;
}

void DucksByNotes::startAfresh()
{
    waitingCount = comingCount = comingTaken = 0;
    hadTheirs = 0;
    since.reset();
}

void DucksByNotes::wait(double noteAt)
{
    if (waitingCount < waiting.size())
        waiting[waitingCount++] = noteAt;
}

/// The shift can move with each frame, so this is asked at each one, also for the notes to come.
bool DucksByNotes::takeWhatIsDue(double shift)
{
    // What is due within half a frame is due now, or the last digit would say on which of two frames a duck begins.
    const auto isDue = [&](double noteAt) { return noteAt + shift + late < now + perFrame / 2; };
    const auto end = waiting.begin() + static_cast<std::ptrdiff_t>(waitingCount);
    const auto left = std::remove_if(waiting.begin(), end, isDue);
    waitingCount = static_cast<std::size_t>(left - waiting.begin());
    bool isAnyDue = left != end;
    for (; comingTaken < comingCount && isDue(coming[comingTaken].noteAt); ++comingTaken) {
        hadTheirs |= coming[comingTaken].bit;
        isAnyDue = true;
    }
    return isAnyDue;
}

double DucksByNotes::openness(const PumperDuck& duck) const
{
    if (!since)
        return 1;
    const double shortest = shortestWay * perFrame;
    if (duck.customCurve != nullptr) {
        if (*since < shortest) {
            const double atShortest = evaluatePumperCurve(*duck.customCurve, std::min(shortest, 1.0));
            return std::lerp(openBefore, atShortest, sCurve(*since / shortest));
        }
        if (*since < 1.0)
            return evaluatePumperCurve(*duck.customCurve, *since);
        const double tail = *since - 1.0;
        if (tail < shortest) {
            const double atEnd = evaluatePumperCurve(*duck.customCurve, 1.0);
            return std::lerp(atEnd, 1.0, sCurve(tail / shortest));
        }
        return 1.0;
    }
    const double down = std::max(duck.attack, shortest);
    if (*since < down)
        return openBefore * sCurve(1 - *since / down);
    return wayBack((*since - down - duck.hold) / std::max(duck.release, shortest), duck.shape);
}

} // namespace iconsequence
