#include "SquashHistory.h"

#include <cmath>

namespace iconsequence::mixer {

namespace {
constexpr double perSecond = WatchedCompressor::piecesPerSecond;

// Sound comes in blocks, and a large one can be a little late. The picture waits for it so long, or it would get holes.
// It is never farther behind the sound than that.
constexpr double longestWait = 0.1;

bool canBeSeen(const CompressedPiece& piece)
{
    constexpr float leastSquashed = 0.05f;
    return inDecibels(piece.before) > SquashHistory::quietest || piece.squashed >= leastSquashed;
}
} // namespace

float inDecibels(float level)
{
    constexpr float nothing = 1e-9f;
    return 20 * std::log10(std::max(nothing, level));
}

bool SquashHistory::update(std::vector<CompressedPiece> workedOut, Clock::time_point now, double delaySeconds)
{
    const auto secondsSince = [now](Clock::time_point then) {
        return std::chrono::duration<double>(now - then).count();
    };
    if (!workedOut.empty())
        waiting.add(std::move(workedOut), now, delaySeconds);
    while (const auto next = waiting.next(now)) {
        heard.insert(heard.end(), next->begin(), next->end());
        lastHeard = now;
    }

    due = std::min(due + secondsSince(std::exchange(lastUpdate, now).value_or(now)) * perSecond,
                   static_cast<double>(pieceCount));
    auto count = static_cast<size_t>(due);
    due -= static_cast<double>(count);
    if (count > heard.size() && lastHeard && secondsSince(*lastHeard) < longestWait) {
        count = heard.size();
        due = 0;
    }
    constexpr auto mostWaiting = static_cast<size_t>(longestWait * perSecond);
    if (heard.size() > count + mostWaiting)
        count = std::min(pieceCount, heard.size() - mostWaiting);
    if (count == 0)
        return false;

    const auto fromSound = static_cast<std::ptrdiff_t>(std::min(count, heard.size()));
    const auto gap = std::shift_left(shown.begin(), shown.end(), static_cast<std::ptrdiff_t>(count));
    std::fill(std::copy_n(heard.begin(), fromSound, gap), shown.end(), CompressedPiece{});
    heard.erase(heard.begin(), heard.begin() + fromSound);
    const bool wasEmpty = std::exchange(isEmpty, std::none_of(shown.begin(), shown.end(), canBeSeen));
    return !isEmpty || !wasEmpty;
}

void SquashHistory::clear()
{
    *this = {};
}

float SquashHistory::mostSquashedIn(double lastSeconds) const
{
    const auto count = static_cast<std::ptrdiff_t>(lastSeconds * perSecond);
    const auto isLess = [](const auto& one, const auto& other) { return one.squashed < other.squashed; };
    return std::max_element(shown.end() - count, shown.end(), isLess)->squashed;
}

float SquashHistory::squashedNow() const
{
    return mostSquashedIn(0.05); // About as long as one picture stands.
}

float SquashHistory::mostSquashed() const
{
    return mostSquashedIn(1);
}

std::optional<SquashHistory::Loudest> SquashHistory::loudest() const
{
    CompressedPiece most;
    for (const auto& piece : shown) {
        most.before = std::max(most.before, piece.before);
        most.after = std::max(most.after, piece.after);
    }
    const Loudest result{inDecibels(most.before), inDecibels(most.after)};
    return result.before > quietest ? std::optional{result} : std::nullopt;
}

} // namespace iconsequence::mixer
