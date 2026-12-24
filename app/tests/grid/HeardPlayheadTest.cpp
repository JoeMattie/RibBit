#include "app.h"
#include "grid/HeardPlayhead.h"

#include <doctest/doctest.h>

using namespace iconsequence;
using namespace std::chrono_literals;

namespace {
const HeardPlayhead::Clock::time_point start{};

Playhead playingStep(int step, PlayState state = PlayState::playing)
{
    return {.state = state, .position = {.pattern = PatternId{1}, .orderIndex = 0, .step = step}};
}
} // namespace

TEST_CASE("a step shows when it is heard, not when it is worked out")
{
    HeardPlayhead playhead;
    CHECK_FALSE(playhead.update(playingStep(3), start, 0.2));
    CHECK(playhead.heard().state == PlayState::stopped);

    CHECK_FALSE(playhead.update(playingStep(3), start + 199ms, 0.2));
    CHECK(playhead.update(playingStep(3), start + 200ms, 0.2));
    CHECK(playhead.heard().position.step == 3);
    CHECK_FALSE(playhead.update(playingStep(3), start + 216ms, 0.2));
}

TEST_CASE("without a delay a step shows at once")
{
    HeardPlayhead playhead;
    CHECK(playhead.update(playingStep(0), start, 0.0));
    CHECK(playhead.heard().position.step == 0);
    CHECK(playhead.heard().state == PlayState::playing);
}

TEST_CASE("several steps can be on their way to the ears at once")
{
    const auto stepAt = [](auto sinceStart) { return sinceStart < 0ms ? 0 : static_cast<int>(sinceStart / 60ms); };
    HeardPlayhead playhead;

    for (auto sinceStart = 0ms; sinceStart < 1500ms; sinceStart += 16ms) {
        playhead.update(playingStep(stepAt(sinceStart)), start + sinceStart, 0.25);

        // A change is noticed up to one refresh late, once when it is worked out and once when it is heard.
        const auto shown = playhead.heard().position.step;
        CHECK((shown == stepAt(sinceStart - 250ms) || shown == stepAt(sinceStart - 250ms - 32ms)));
    }
}

TEST_CASE("stopping is held back like everything else")
{
    HeardPlayhead playhead;
    playhead.update(playingStep(7), start, 0.1);
    playhead.update(playingStep(8, PlayState::stopped), start + 50ms, 0.1);

    CHECK(playhead.update(playingStep(8, PlayState::stopped), start + 100ms, 0.1));
    CHECK(playhead.heard().state == PlayState::playing);
    CHECK(playhead.heard().position.step == 7);

    CHECK(playhead.update(playingStep(8, PlayState::stopped), start + 150ms, 0.1));
    CHECK(playhead.heard().state == PlayState::stopped);
    CHECK(playhead.heard().position.step == 8);
}

TEST_CASE("steps stay in order when the delay suddenly shrinks")
{
    HeardPlayhead playhead;
    playhead.update(playingStep(1), start, 0.3);
    playhead.update(playingStep(2), start + 60ms, 0.01);

    CHECK_FALSE(playhead.update(playingStep(2), start + 299ms, 0.01));
    CHECK(playhead.update(playingStep(2), start + 300ms, 0.01));
    CHECK(playhead.heard().position.step == 2);
}

TEST_CASE("a delay that makes no sense does not freeze the playhead")
{
    HeardPlayhead playhead;
    CHECK(playhead.update(playingStep(1), start, -5.0));
    CHECK(playhead.delaySeconds() == 0.0);
    playhead.update(playingStep(2), start + 10ms, 1.0e9);
    CHECK(playhead.delaySeconds() == 2.0);
    CHECK(playhead.update(playingStep(2), start + 2010ms, 1.0e9));
}
