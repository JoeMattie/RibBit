#include "HeardRound.h"

#include <algorithm>
#include <cmath>

namespace iconsequence::mixer {

namespace {
using namespace std::chrono_literals;
constexpr float shortestToFollow = 1.0f / 3; // In seconds. Shorter rounds are drawn anew no more often than that.

float loudestIn(const WatchedRound::Seen& round)
{
    return *std::ranges::max_element(round.loudness);
}
} // namespace

void HeardRound::update(const WatchedRound::Seen& workedOut, Clock::time_point now, double delaySeconds)
{
    waiting.add(workedOut, now, delaySeconds);
    while (const auto next = waiting.next(now))
        take(*next, now);
}

void HeardRound::take(const WatchedRound::Seen& next, Clock::time_point now)
{
    followHits(next.hits, now);
    if (next.share && next.seconds < shortestToFollow) {
        if (lastShortRounds && std::chrono::duration<float>(now - *lastShortRounds).count() < shortestToFollow)
            return;
        lastShortRounds = now;
        beginRound();
    } else if (next.share && heard.share && std::abs(*next.share - *heard.share) > 0.5f) {
        beginRound();
    }
    heard = next;
}

void HeardRound::followHits(std::uint32_t count, Clock::time_point now)
{
    constexpr auto shortestLight = 334ms; // So it cannot light up more than 3 times in any second.
    if (count > hitsBefore.value_or(count))
        litUntil = now + shortestLight;
    hitsBefore = count;
}

float HeardRound::lightOfHit(Clock::time_point now) const
{
    constexpr std::chrono::duration<float> sinksWithin = 150ms;
    if (!litUntil)
        return 0;
    return std::clamp(1 - (now - *litUntil) / sinksWithin, 0.0f, 1.0f);
}

void HeardRound::beginRound()
{
    loudestBefore = {loudestIn(heard), loudestBefore[0]};
}

void HeardRound::clear()
{
    *this = {};
}

HeardRound::Picture HeardRound::picture(bool showsPlace) const
{
    constexpr float quietest = 0.0001f; // Nobody hears less, so it should not fill the screen.
    const float loudest = std::max({quietest, loudestIn(heard), loudestBefore[0], loudestBefore[1]});
    Picture picture;
    std::ranges::transform(heard.loudness, picture.loudness.begin(), [=](float there) { return there / loudest; });
    if (showsPlace && heard.seconds >= shortestToFollow)
        picture.share = heard.share;
    return picture;
}

} // namespace iconsequence::mixer
