#include "synth/mix/PumperEffect.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

namespace iconsequence {

namespace {

constexpr double moveSeconds = 0.02;      // As for a fader.
constexpr double shortestJump = 0.004;    // From whole to silent, after whatever makes it jump.
constexpr double shortestWay = 0.006;     // Down or back. The S-curve is then as steep as such a jump.
constexpr double secondsAfterStop = 0.15; // A quicker return would sound like a bump in the last notes.
constexpr double earliestHalf = 0.1;      // Of the release, until half of the sound is back at the lowest shape.
constexpr int mostAtOnce = 32;

/// Whether any of a track goes through.
bool isUsed(const SmoothGain& amount)
{
    return !amount.isStill() || amount.now() != 0;
}

/// The lowest, for something that is not a number. `partsInOne` is how the song counts this setting.
template <typename Setting>
HeardValue withinRange(HeardValue value, float partsInOne = 1)
{
    const float lowest = static_cast<float>(Setting::lowest) / partsInOne;
    const float highest = static_cast<float>(Setting::highest) / partsInOne;
    return {std::min(std::max(lowest, value.now), highest), value.slides};
}

/// Silence has no number of decibels, so it counts as 100. A gain can be a hair below 0 while Depth slides to 100%.
float decibelsBelowWhole(float gain)
{
    constexpr float quietest = 0.00001f;
    return std::clamp(-20 * std::log10(std::max(gain, quietest)), 0.0f, 100.0f);
}

/// From 0 to 1 without a corner at either end.
double curve(double share)
{
    const double x = std::clamp(share, 0.0, 1.0);
    return x * x * (3 - 2 * x);
}

/// How far the sound is back after this share of the release. One shape is the mirror image of another one, and the one
/// in the middle is the plain curve.
double wayBack(double share, double shape)
{
    const double x = std::clamp(share, 0.0, 1.0);
    const double halfAt = std::lerp(earliestHalf, 1 - earliestHalf, shape);
    return curve(x / ((1 / (1 - halfAt) - 2) * (1 - x) + 1));
}

} // namespace

PumperEffect::PumperEffect(double sampleRateToUse)
    : sampleRate(sampleRateToUse), moveFrames(static_cast<int>(moveSeconds * sampleRateToUse))
{
    set(settings);
}

void PumperEffect::follow(const HeardPumper& pumper, const Amounts& amounts)
{
    if (pumper != settings)
        set(pumper);
    if (!hasTracks()) // Nobody can hear a jump.
        arrive();
    moveTo(amounts);
    isIn = true;
}

void PumperEffect::leave()
{
    isIn = false;
    moveTo({});
}

bool PumperEffect::hasTracks() const
{
    return std::ranges::any_of(amountOf, isUsed);
}

void PumperEffect::set(const HeardPumper& wanted)
{
    settings = wanted;
    // The next two count at once, and the gain takes its way from where it is.
    steps = static_cast<int>(std::lround(withinRange<PumperSteps>(wanted.steps).now));
    period = sampleRate / static_cast<double>(withinRange<PumperSpeed>(wanted.speed, 10).now);
    depth.follow(shareOf(withinRange<PumperDepth>(wanted.depth)), moveFrames);
    attack.follow(shareOf(withinRange<PumperAttack>(wanted.attack)), moveFrames);
    hold.follow(shareOf(withinRange<PumperHold>(wanted.hold)), moveFrames);
    release.follow(shareOf(withinRange<PumperRelease>(wanted.release)), moveFrames);
    shape.follow(shareOf(withinRange<PumperShape>(wanted.shape)), moveFrames);
    shift.follow(shareOf(withinRange<PumperShift>(wanted.shift)), moveFrames);
}

void PumperEffect::moveTo(const Amounts& amounts)
{
    for (std::size_t track = 0; track < amounts.size(); ++track) {
        if (isNew)
            amountOf[track].jumpTo(amounts[track].now);
        else if (isIn)
            amountOf[track].follow(amounts[track], moveFrames);
        else // Also when the amount slides, because the whole way there is more than one piece of a slide.
            amountOf[track].moveTo(amounts[track].now, moveFrames);
    }
    isNew = false;
}

void PumperEffect::arrive()
{
    for (SmoothGain* setting : {&depth, &attack, &hold, &release, &shape, &shift})
        setting->arrive();
    for (SmoothGain& amount : amountOf)
        amount.arrive();
    jumps = true;
    stretch.reset();
}

void PumperEffect::letThrough(const TrackBlocks& tracks, const std::optional<PlaceInPattern>& place, Squash* shown)
{
    const int frames = tracks.front().frames();
    followRounds(place);
    const bool isHeard = hasTracks();
    float lowest = 1;
    float last = 1;
    for (int done = 0; done < frames; done += mostAtOnce) {
        const int count = std::min(mostAtOnce, frames - done);
        letThrough(tracks, place, done, count);
        if (shown == nullptr || !isIn)
            continue;
        last = isHeard ? gain : gainUnheard(place, done + count - 1);
        lowest = std::min(lowest, last); // Between two of these looks is less than a thousandth of a second.
    }
    if (shown != nullptr && isIn)
        *shown = {.most = decibelsBelowWhole(lowest), .last = decibelsBelowWhole(last)};
}

/// Without Sync, the place in a round is the time since the pattern began. When Speed or the tempo changes late in a
/// pattern, that would run through many rounds in a moment, and a slide would buzz. So the round goes on from where it
/// is. A new pattern, a jump, Play and a track that comes in after silence take it back to where the song has it. So
/// it is the same in every run.
void PumperEffect::followRounds(const std::optional<PlaceInPattern>& place)
{
    if (!place) {
        stretch.reset();
        return;
    }
    const double ticks = period * place->ticks.perFrame();
    if (settings.sync || stretch != place->stretch)
        ahead = 0;
    else if (ticks != ticksBefore)
        ahead += place->tickAt(0) / ticksBefore - place->tickAt(0) / ticks;
    ticksBefore = ticks;
    stretch = place->stretch;
}

void PumperEffect::letThrough(
    const TrackBlocks& tracks, const std::optional<PlaceInPattern>& place, int start, int frames)
{
    if (std::ranges::none_of(amountOf, isUsed)) {
        gain = 1;
        jumps = true;
        return;
    }
    std::array<float, mostAtOnce> changes{};
    for (int frame = 0; frame < frames; ++frame)
        changes[static_cast<std::size_t>(frame)] = next(place, start + frame) - 1;

    for (std::size_t track = 0; track < tracks.size(); ++track) {
        if (!isUsed(amountOf[track]))
            continue;
        const StereoBlock block = tracks[track].part(start, frames);
        for (std::size_t frame = 0; frame < block.left.size(); ++frame) {
            const float change = amountOf[track].next() * changes[frame];
            block.left[frame] += change * block.left[frame];
            block.right[frame] += change * block.right[frame];
        }
    }
}

/// What a sound that goes through is multiplied by.
float PumperEffect::next(const std::optional<PlaceInPattern>& place, int frame)
{
    const float deep = depth.next();
    const Duck duck{attack.next(), hold.next(), release.next(), shape.next(), shift.next()};
    const float aim = place ? 1 - deep * static_cast<float>(1 - openness(*place, frame, duck)) : 1.0f;
    const auto most = static_cast<float>(1 / ((place ? shortestJump : secondsAfterStop) * sampleRate));
    if (std::exchange(jumps, false) || std::abs(aim - gain) <= most)
        gain = aim;
    else
        gain += std::copysign(most, aim - gain);
    return gain;
}

/// The same for a picture while nothing goes through. No jump clicks then.
float PumperEffect::gainUnheard(const std::optional<PlaceInPattern>& place, int frame) const
{
    const Duck duck{attack.now(), hold.now(), release.now(), shape.now(), shift.now()};
    return place ? 1 - depth.now() * static_cast<float>(1 - openness(*place, frame, duck)) : 1.0f;
}

/// How far the sound is back, from 0 to 1. It goes by nothing but the place, so it is the same each time.
///
/// The next step can be anywhere in a round, as after a jump or at the end of a short pattern. So during the step
/// before, the sound goes over to where it would be if it were on its way there. When the song ends, that is all the
/// way back, because it must not go down for a beat that never comes.
double PumperEffect::openness(const PlaceInPattern& place, int frame, const Duck& duck) const
{
    const double tick = place.tickAt(frame);
    const double now = openness(place, roundOf(place, place.step, ahead), tick, duck);
    const bool isInSameRound = place.goesOn || (place.nextStep == place.step + 1 && ahead == 0);
    if (isInSameRound)
        return now;
    const auto begins = static_cast<double>(stepStartTick(place.step, place.shuffle));
    const auto ends = static_cast<double>(stepStartTick(place.step + 1, place.shuffle));
    const double after = place.nextStep
        ? openness(place, roundOf(place, *place.nextStep, 0),
              static_cast<double>(stepStartTick(*place.nextStep, place.shuffle)) + tick - ends, duck)
        : 1.0;
    return std::lerp(now, after, curve((tick - begins) / (ends - begins)));
}

/// The same for a tick as this round has it, also when the tick lies outside of that round.
double PumperEffect::openness(const PlaceInPattern& place, const Round& round, double tick, const Duck& duck) const
{
    const double shortest = shortestWay * sampleRate * place.ticks.perFrame() / round.ticks;
    const double down = std::max(duck.attack, shortest);
    const double back = std::max(duck.release, shortest);
    const auto afterDuck = [&](double share) { return wayBack((share - duck.hold) / back, duck.shape); };

    const double sinceBeat = (tick - round.begins) / round.ticks - duck.shift;
    const double share = sinceBeat - std::floor(sinceBeat); // Of a round, since the sound was all the way down.
    if (share < 1 - down)
        return afterDuck(share);
    return afterDuck(1 - down) * curve((1 - share) / down);
}

/// With Sync, a round begins when its first step is heard, so also late by the shuffle.
PumperEffect::Round PumperEffect::roundOf(const PlaceInPattern& place, int step, double roundsAhead) const
{
    if (!settings.sync) {
        const double ticks = period * place.ticks.perFrame();
        return {-roundsAhead * ticks, ticks}; // They are all alike, so the first one will do.
    }
    const int first = step / steps * steps;
    const auto begins = static_cast<double>(stepStartTick(first, place.shuffle));
    return {begins, static_cast<double>(stepStartTick(first + steps, place.shuffle)) - begins};
}

} // namespace iconsequence
