#pragma once

#include "../sound/UntilHeard.h"
#include "synth/mix/WatchedPieces.h"

#include <vector>

namespace iconsequence::mixer {

// Lets the pieces that the engine hands over run into a picture when they are heard, one after the other and as fast as
// time goes by. While no sound comes, silence runs in, so that the picture runs empty.
template <typename Piece>
class RunningPieces {
public:
    using Clock = LiveEngine::Clock;
    static constexpr int perSecond = WatchedPieces<Piece>::piecesPerSecond;

    explicit RunningPieces(size_t mostThatPictureHolds) : mostAtOnce(mostThatPictureHolds) {}

    // Those that run in now, the oldest first. Call this whenever the picture can be drawn again. `workedOut` comes
    // from WatchedPieces::takeNew(), and the delay from HeardPlayhead.
    std::vector<Piece> next(std::vector<Piece> workedOut, Clock::time_point now, double delaySeconds)
    {
        const auto secondsSince = [now](Clock::time_point then) {
            return std::chrono::duration<double>(now - then).count();
        };
        if (!workedOut.empty())
            waiting.add(std::move(workedOut), now, delaySeconds);
        while (const auto block = waiting.next(now)) {
            heard.insert(heard.end(), block->begin(), block->end());
            lastHeard = now;
        }

        due = std::min(due + secondsSince(std::exchange(lastUpdate, now).value_or(now)) * perSecond,
                       static_cast<double>(mostAtOnce));
        auto count = static_cast<size_t>(due);
        due -= static_cast<double>(count);
        if (count > heard.size() && lastHeard && secondsSince(*lastHeard) < longestWait) {
            count = heard.size();
            due = 0;
        }
        constexpr auto mostWaiting = static_cast<size_t>(longestWait * perSecond);
        if (heard.size() > count + mostWaiting)
            count = std::min(mostAtOnce, heard.size() - mostWaiting);

        const auto fromSound = heard.begin() + static_cast<std::ptrdiff_t>(std::min(count, heard.size()));
        std::vector<Piece> result(heard.begin(), fromSound);
        heard.erase(heard.begin(), fromSound);
        result.resize(count);
        return result;
    }

private:
    // Sound comes in blocks, and a large one can be a little late. The picture waits for it so long, or it would get
    // holes. It is never farther behind the sound than that.
    static constexpr double longestWait = 0.1;

    size_t mostAtOnce;
    UntilHeard<std::vector<Piece>> waiting;
    std::deque<Piece> heard; // It can already be heard, but its place in the picture has not come yet.
    double due = 0;          // So many pieces should run in by now.
    std::optional<Clock::time_point> lastUpdate, lastHeard;
};

} // namespace iconsequence::mixer
