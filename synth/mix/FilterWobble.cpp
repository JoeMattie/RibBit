#include "synth/mix/FilterWobble.h"

#include "synth/instruments/LfoWave.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

namespace {

constexpr float mostOctaves = 4;         // As the LFO of a sound.
constexpr double moveSeconds = 0.02;     // As for a fader.
constexpr double secondsUntilRest = 0.2; // As for a tremolo, and so are the next two.
constexpr double secondsOfTurn = 0.006;
constexpr double shortestJump = 0.004;   // From one end to the other, after whatever makes it jump.

using Shape = TrackFilter::Shape;

constexpr LfoShape asOfLfo(Shape shape)
{
    static_assert(static_cast<int>(Shape::sine) == static_cast<int>(LfoShape::sine));
    static_assert(static_cast<int>(Shape::ramp) == static_cast<int>(LfoShape::ramp));
    static_assert(static_cast<int>(Shape::square) == static_cast<int>(LfoShape::square));
    static_assert(static_cast<int>(Shape::random) == static_cast<int>(LfoShape::random));
    return static_cast<LfoShape>(shape);
}

} // namespace

FilterWobble::FilterWobble(double sampleRateToUse)
    : sampleRate(sampleRateToUse)
    , framesUntilRest(static_cast<int>(secondsUntilRest * sampleRateToUse))
    , mostPerFrame(2 / (shortestJump * sampleRateToUse))
    , quietFrames(framesUntilRest)
{
}

void FilterWobble::follow(const HeardFilter& filter, double stepFramesNow)
{
    const double stepFrames = stepFramesNow >= 1 ? stepFramesNow : 1; // Also for what is not a number.
    const HeardValue percent = withinRange<Wobble>(filter.wobble);
    amount.follow({mostOctaves * percent.now / 100, percent.slides}, static_cast<int>(moveSeconds * sampleRate));
    shape = filter.shape;
    const RoundsInSong::Length length{.sync = filter.sync,
        .twelfths = filter.steps.twelfths(),
        .frames = sampleRate / static_cast<double>(withinRange<WobbleSpeed>(filter.speed, 100).now),
        .isOfWholeSong = !filter.sync || filter.steps.twelfths() > StepLength::longest().twelfths(),
        .framesOfJump = secondsOfTurn * sampleRate};
    waves.follow(length);
    framesWithoutSong = filter.sync ? filter.steps.of(stepFrames) : length.frames;
}

void FilterWobble::arrive()
{
    amount.arrive();
    rest();
}

void FilterWobble::rest()
{
    if (ahead.share != 0)
        ahead = {0, ahead.number + ahead.toNext, ahead.toNext, ahead.frames};
    waves.startAfresh();
    jumps = true;
}

float FilterWobble::next(const std::optional<PlaceInPattern>& place, int frame, bool isHeard)
{
    if (!place && !isHeard && quietFrames + 1 >= framesUntilRest) {
        quietFrames = framesUntilRest;
        amount.next();
        rest();
        return 0;
    }
    const double aim = place ? nextInSong(*place, frame) : nextWithoutSong(isHeard);
    value = jumps ? aim : value + std::clamp(aim - value, -mostPerFrame, mostPerFrame);
    jumps = false;
    return amount.next() * static_cast<float>(value);
}

double FilterWobble::nextInSong(const PlaceInPattern& place, int frame)
{
    const RoundsInSong::Place at = waves.at(place, frame);
    const Moment now = momentOf(at.now, place);
    quietFrames = 0;
    goOnFrom(now);
    const double aim = valueAt(now);
    if (at.over == 0 || !at.next) // When the song ends, the wave goes on.
        return aim;
    return std::lerp(aim, valueAt(momentOf(*at.next, place)), at.over);
}

double FilterWobble::nextWithoutSong(bool isHeard)
{
    Moment now = ahead;
    now.frames = framesWithoutSong;
    quietFrames = isHeard ? 0 : std::min(quietFrames + 1, framesUntilRest);
    goOnFrom(now);
    return valueAt(now);
}

void FilterWobble::goOnFrom(const Moment& moment)
{
    ahead = moment;
    ahead.share += 1 / moment.frames;
    if (ahead.share >= 1) {
        ahead.share -= std::floor(ahead.share);
        ahead.number += ahead.toNext;
    }
}

/// Backwards, a wave begins at the right end of its round. Its value there is the one of the same round forwards.
FilterWobble::Moment FilterWobble::momentOf(const RoundsInSong::Moment& moment, const PlaceInPattern& place) const
{
    const bool isForwards = place.direction == PlayDirection::forwards;
    const double share = isForwards ? moment.share : 1 - moment.share;
    const double whole = std::floor(share);
    const std::int64_t toNext = isForwards ? moment.toNext : -moment.toNext;
    return {.share = share - whole,
        .number = moment.number + static_cast<std::int64_t>(whole) * toNext,
        .toNext = toNext,
        .frames = moment.ticks / place.ticks.perFrame()};
}

double FilterWobble::valueAt(const Moment& moment) const
{
    const double now = shape == Shape::random ? startOf(moment.number) : lfoWave(asOfLfo(shape), moment.share, random);
    if (shape == Shape::sine)
        return now;
    const bool isBeforeMiddle = shape == Shape::square && moment.share < 0.5;
    const double jump = isBeforeMiddle ? 0.5 : 1;
    const double turn = std::min(0.5, secondsOfTurn * sampleRate / moment.frames);
    const double over = sCurve(1 - (jump - moment.share) / turn);
    if (over == 0)
        return now;
    const double after =
        isBeforeMiddle ? lfoWave(asOfLfo(shape), jump, random) : startOf(moment.number + moment.toNext);
    return std::lerp(now, after, over);
}

/// The value with which this wave begins.
double FilterWobble::startOf(std::int64_t number) const
{
    return shape == Shape::random ? random.at(static_cast<std::uint64_t>(number)) : lfoWave(asOfLfo(shape), 0, random);
}

} // namespace iconsequence
