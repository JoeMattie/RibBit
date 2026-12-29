#include "SentHistory.h"

#include <cmath>

namespace iconsequence::mixer {

namespace {
using Unit = SentHistory::Unit;

constexpr double longestStep = 2 * 60.0 / Tempo::lowest / 4; // In seconds, at half speed.
constexpr int stepsKept = 34, secondsKept = 7;                // A little more than the pictures show.

bool isLoudEnough(const SentHistory::Loudness& part)
{
    constexpr float quietest = 0.0001f;
    return std::max(part.left, part.right) > quietest;
}

SentHistory::Loudness louderOf(SentHistory::Loudness one, SentHistory::Loudness other)
{
    return {std::max(one.left, other.left), std::max(one.right, other.right)};
}
} // namespace

SentHistory::SentHistory(Unit unitToUse)
    : unit(unitToUse),
      running(static_cast<size_t>((unit == Unit::step ? stepsKept * longestStep : secondsKept) *
                                  WatchedSends::piecesPerSecond)),
      shown(static_cast<size_t>((unit == Unit::step ? stepsKept : secondsKept) * partsInUnit()))
{
}

bool SentHistory::update(std::vector<SentPiece> workedOut, Clock::time_point now, double delaySeconds,
                         double stepOfSong)
{
    const auto next = running.next(std::move(workedOut), now, delaySeconds);
    if (next.empty())
        return false;
    for (const auto& piece : next)
        add(piece, unit == Unit::second    ? 1
                   : piece.stepSeconds > 0 ? static_cast<double>(piece.stepSeconds)
                                           : stepOfSong);
    const bool wasEmpty = std::exchange(isEmpty, std::none_of(shown.begin(), shown.end(), isLoudEnough));
    return !isEmpty || !wasEmpty;
}

// At a high tempo, one piece is longer than one part.
void SentHistory::add(const SentPiece& piece, double secondsOfUnit)
{
    const auto countIn = [&piece](Loudness& part) { part = louderOf(part, {piece.left, piece.right}); };
    countIn(shown.front());
    for (partBegun += partsInUnit() / (secondsOfUnit * WatchedSends::piecesPerSecond); partBegun >= 1; --partBegun) {
        shown.pop_back();
        shown.emplace_front();
        countIn(shown.front());
    }
}

void SentHistory::clear()
{
    *this = SentHistory{unit};
}

SentHistory::Loudness SentHistory::at(float ago) const
{
    const auto part = static_cast<double>(ago) * partsInUnit() - partBegun + 1;
    return shown[static_cast<size_t>(juce::jlimit(0.0, static_cast<double>(shown.size() - 1), part))];
}

SentHistory::Loudness SentHistory::loudestBetween(float ago, float longerAgo) const
{
    const auto last = shown.size() - 1;
    const auto placeOf = [&](float time) { // The middle of a part is at a whole number.
        const auto place = static_cast<double>(time) * partsInUnit() - partBegun + 0.5;
        return juce::jlimit(0.0, static_cast<double>(last), place);
    };
    const auto softAt = [&](double place) {
        const auto part = static_cast<size_t>(place);
        const auto way = static_cast<float>(place - std::floor(place));
        const auto& one = shown[part];
        const auto& next = shown[std::min(part + 1, last)];
        return Loudness{one.left + way * (next.left - one.left), one.right + way * (next.right - one.right)};
    };
    const auto begin = placeOf(ago), end = placeOf(longerAgo);
    auto loudest = louderOf(softAt(begin), softAt(end));
    for (auto part = static_cast<size_t>(std::ceil(begin)); part <= static_cast<size_t>(end); ++part)
        loudest = louderOf(loudest, shown[part]);
    return loudest;
}

} // namespace iconsequence::mixer
