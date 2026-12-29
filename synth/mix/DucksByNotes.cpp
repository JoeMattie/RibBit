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

void DucksByNotes::beginBlock(const Sidechains& sidechains, int track, int frames, double roundFrames, double shift)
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
    const bool hadItsDuck = (std::exchange(hadTheirs, hadTheirs & ~std::uint64_t{1}) & 1) != 0;
    if (notes.begin.test(index) && !hadItsDuck)
        wait(now);
    std::uint64_t bit = 1;
    for (const StepAhead& ahead : notes.ahead) {
        bit <<= 1;
        const double noteAt = now + static_cast<double>(ahead.framesUntil) * perFrame;
        if (noteAt + shift + late >= now + frames * perFrame)
            break;
        if (!ahead.notes.test(index) || (hadTheirs & bit) != 0)
            continue;
        hadTheirs |= bit;
        wait(noteAt);
    }
}

double DucksByNotes::next(const PumperDuck& duck)
{
    if (waitingCount > 0 && takeWhatIsDue(duck.shift)) {
        openBefore = openness(duck);
        since = 0;
    }
    const double open = openness(duck);
    now += perFrame;
    if (since) {
        const bool isOver = *since > duck.attack + duck.hold && open == 1;
        since = isOver ? std::nullopt : std::optional(*since + perFrame);
    }
    return open;
}

std::optional<double> DucksByNotes::shareOfRound(const PumperDuck& duck) const
{
    if (!since)
        return std::nullopt;
    return *since - std::max(duck.attack, shortestWay * perFrame) + duck.shift;
}

void DucksByNotes::startAfresh()
{
    waitingCount = 0;
    since.reset();
}

void DucksByNotes::wait(double noteAt)
{
    if (waitingCount < waiting.size())
        waiting[waitingCount++] = noteAt;
}

/// What is due within half a frame is due now, or the last digit would say on which of two frames a duck begins.
bool DucksByNotes::takeWhatIsDue(double shift)
{
    const auto end = waiting.begin() + static_cast<std::ptrdiff_t>(waitingCount);
    const auto left =
        std::remove_if(waiting.begin(), end, [&](double noteAt) { return noteAt + shift + late < now + perFrame / 2; });
    waitingCount = static_cast<std::size_t>(left - waiting.begin());
    return left != end;
}

double DucksByNotes::openness(const PumperDuck& duck) const
{
    if (!since)
        return 1;
    const double shortest = shortestWay * perFrame;
    const double down = std::max(duck.attack, shortest);
    if (*since < down)
        return openBefore * sCurve(1 - *since / down);
    return wayBack((*since - down - duck.hold) / std::max(duck.release, shortest), duck.shape);
}

} // namespace iconsequence
