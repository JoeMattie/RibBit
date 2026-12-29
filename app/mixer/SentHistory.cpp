#include "SentHistory.h"

namespace iconsequence::mixer {

static bool isLoudEnough(const SentHistory::Loudness& part)
{
    constexpr float quietest = 0.0001f;
    return std::max(part.left, part.right) > quietest;
}

bool SentHistory::update(std::vector<SentPiece> workedOut, Clock::time_point now, double delaySeconds,
                         double stepOfSong)
{
    const auto next = running.next(std::move(workedOut), now, delaySeconds);
    if (next.empty())
        return false;
    for (const auto& piece : next)
        add(piece, piece.stepSeconds > 0 ? static_cast<double>(piece.stepSeconds) : stepOfSong);
    const bool wasEmpty = std::exchange(isEmpty, std::none_of(shown.begin(), shown.end(), isLoudEnough));
    return !isEmpty || !wasEmpty;
}

// At a high tempo, one piece is longer than one part.
void SentHistory::add(const SentPiece& piece, double stepSeconds)
{
    const auto countIn = [&piece](Loudness& part) {
        part.left = std::max(part.left, piece.left);
        part.right = std::max(part.right, piece.right);
    };
    countIn(shown.front());
    for (partBegun += partsInStep / (stepSeconds * WatchedSends::piecesPerSecond); partBegun >= 1; --partBegun) {
        shown.pop_back();
        shown.emplace_front();
        countIn(shown.front());
    }
}

void SentHistory::clear()
{
    *this = {};
}

SentHistory::Loudness SentHistory::at(float stepsAgo) const
{
    const auto part = static_cast<double>(stepsAgo * partsInStep) - partBegun + 1;
    return shown[static_cast<size_t>(juce::jlimit(0.0, static_cast<double>(shown.size() - 1), part))];
}

} // namespace iconsequence::mixer
