#include "SquashHistory.h"

#include <cmath>

namespace iconsequence::mixer {

namespace {
constexpr double perSecond = WatchedCompressor::piecesPerSecond;

bool canBeSeen(const CompressedPiece& piece)
{
    constexpr float leastSquashed = 0.05f;
    return inDecibels(std::max(piece.before, piece.after)) > SquashHistory::quietest ||
           piece.squashed >= leastSquashed;
}
} // namespace

float inDecibels(float level)
{
    constexpr float nothing = 1e-9f;
    return 20 * std::log10(std::max(nothing, level));
}

bool SquashHistory::update(std::vector<CompressedPiece> workedOut, Clock::time_point now, double delaySeconds)
{
    const auto next = running.next(std::move(workedOut), now, delaySeconds);
    if (next.empty())
        return false;
    const auto gap = std::shift_left(shown.begin(), shown.end(), static_cast<std::ptrdiff_t>(next.size()));
    std::copy(next.begin(), next.end(), gap);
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
    return std::max(result.before, result.after) > quietest ? std::optional{result} : std::nullopt;
}

} // namespace iconsequence::mixer
