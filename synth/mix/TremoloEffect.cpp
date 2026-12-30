#include "synth/mix/TremoloEffect.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace iconsequence {

namespace {

constexpr double moveSeconds = 0.02;     // As for a fader.
constexpr double shortestJump = 0.004;   // From whole to silent, after whatever makes it jump.
constexpr double secondsOfTurn = 0.006;  // Up or down. The S-curve is then as steep as such a jump.
constexpr double secondsUntilRest = 0.2; // Longer than the pauses in a sound, and than those of quick keys.

/// Whether any of a track goes through.
bool isUsed(const SmoothGain& amount)
{
    return !amount.isStill() || amount.now() != 0;
}

double withoutWholes(double share)
{
    return share - std::floor(share);
}

constexpr std::int64_t timesIn(std::int64_t number, std::int64_t size)
{
    return number >= 0 ? number / size : -((size - 1 - number) / size);
}

double wrapStepPhase(double phase, int count)
{
    return phase - std::floor(phase / count) * count;
}

std::int32_t stepIndexOf(double phase, int count)
{
    const double wrapped = wrapStepPhase(phase, count);
    return static_cast<std::int32_t>(std::clamp(static_cast<int>(std::floor(wrapped)), 0, count - 1));
}

/// From 0 to 1. Holds each step at its level and transitions into the next step over the last `turn` of the step.
double stepLoudnessAt(std::span<const float> levels, double phase, double turn)
{
    const auto count = static_cast<int>(levels.size());
    const double wrapped = wrapStepPhase(phase, count);
    const int index = std::clamp(static_cast<int>(std::floor(wrapped)), 0, count - 1);
    const double inStep = wrapped - index;
    const double current = static_cast<double>(levels[static_cast<std::size_t>(index)]);
    const double after = static_cast<double>(levels[static_cast<std::size_t>((index + 1) % count)]);
    if (current == after)
        return current;
    return std::lerp(current, after, sCurve((inStep - (1.0 - turn)) / turn));
}

/// A sample that is infinite or not a number becomes silence.
float changed(float sample, float change)
{
    return std::isfinite(sample) ? sample + change * sample : 0.0f;
}

/// From 0 to 1. It is loud when the wave begins, turns quiet until the middle and loud again until the end. `turn` is
/// the share of the wave that each of the two takes. At its most, a half, the whole wave is round.
double loudnessAt(double share, double turn)
{
    const double inWave = withoutWholes(share);
    const bool isFirstHalf = inWave < 0.5;
    const double turned = sCurve(((isFirstHalf ? inWave : inWave - 0.5) - (0.5 - turn)) / turn);
    return isFirstHalf ? 1 - turned : turned;
}

} // namespace

/// The right side comes later. A sharp wave would then cut off the beginning of a sound there. So the longer the loud
/// part of a wave is, the more of it comes before the wave begins, until both sides are loud at that moment.
TremoloGains gainsInWave(const TremoloWave& wave, double share, double shortestTurn)
{
    const double turn = std::min(0.5, std::max((1 - wave.shape) / 2, shortestTurn));
    const auto gainAt = [&](double moment) {
        return static_cast<float>(1 - wave.depth * (1 - loudnessAt(moment, turn)));
    };
    const double later = wave.stereo / 2;
    const double early = std::min({later, 0.5 - turn, 0.5 - later}); // At 100% the left one has the beginning alone.
    const float left = gainAt(share + early);
    return {left, wave.stereo == 0 ? left : gainAt(share + early - later)};
}

TremoloGains gainsInSteps(
    const TremoloWave& wave, std::span<const float> stepLevels, double stepPhase, double shortestTurn)
{
    if (stepLevels.empty())
        return {};
    const double turn = std::clamp(1.0 - wave.shape, std::min(1.0, shortestTurn), 1.0);
    const auto gainAt = [&](double phase) {
        return static_cast<float>(1.0 - wave.depth * (1.0 - stepLoudnessAt(stepLevels, phase, turn)));
    };
    const float left = gainAt(stepPhase);
    if (wave.stereo == 0.0)
        return {left, left};
    const double later = wave.stereo * (static_cast<double>(stepLevels.size()) * 0.5);
    return {left, gainAt(stepPhase - later)};
}

TremoloEffect::TremoloEffect(double sampleRateToUse)
    : sampleRate(sampleRateToUse)
    , moveFrames(static_cast<int>(moveSeconds * sampleRateToUse))
    , framesUntilRest(static_cast<int>(secondsUntilRest * sampleRateToUse))
    , mostPerFrame(static_cast<float>(1 / (shortestJump * sampleRateToUse)))
    , quietFrames(framesUntilRest)
{
    set(settings);
}

void TremoloEffect::follow(const HeardTremolo& tremolo, const Amounts& amounts, double stepFramesNow)
{
    stepFrames = stepFramesNow >= 1 ? stepFramesNow : 1; // Also for what is not a number.
    if (tremolo != settings)
        set(tremolo);
    if (!hasTracks()) // Nobody can hear a jump.
        arrive();
    moveTo(amounts);
    isIn = true;
}

void TremoloEffect::leave()
{
    isIn = false;
    activeStepNow = -1;
    wasInSong = false;
    moveTo({});
}

bool TremoloEffect::hasTracks() const
{
    return std::ranges::any_of(amountOf, isUsed);
}

void TremoloEffect::set(const HeardTremolo& wanted)
{
    settings = wanted;
    // The length counts at once, and the gains take their way from where they are.
    length = {.sync = wanted.sync,
        .twelfths = wanted.steps.twelfths(),
        .frames = sampleRate / static_cast<double>(withinRange<TremoloSpeed>(wanted.speed, 10).now),
        .isOfWholeSong = wanted.useSteps && !wanted.sync,
        .framesOfJump = wanted.useSteps ? secondsOfTurn * sampleRate : 0.0};
    waves.follow(length);
    depth.follow(shareOf(withinRange<TremoloDepth>(wanted.depth)), moveFrames);
    shape.follow(shareOf(withinRange<TremoloShape>(wanted.shape)), moveFrames);
    stereo.follow(shareOf(withinRange<TremoloStereo>(wanted.stereo)), moveFrames);
    patternLength = stepCountOf(wanted.patternLength);
    for (std::size_t index = 0; index < tremoloStepCount; ++index)
        stepLevels[index] = static_cast<float>(wanted.stepLevels[index].value()) / 100.0f;
    if (!wanted.useSteps) {
        activeStepNow = -1;
        wasInSong = false;
    } else if (activeStepNow >= patternLength) {
        activeStepNow %= patternLength;
    }
}

void TremoloEffect::moveTo(const Amounts& amounts)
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

void TremoloEffect::arrive()
{
    for (SmoothGain* setting : {&depth, &shape, &stereo})
        setting->arrive();
    for (SmoothGain& amount : amountOf)
        amount.arrive();
    jumps = true;
    waves.startAfresh();
}

void TremoloEffect::letThrough(const TrackBlocks& tracks, const std::optional<PlaceInPattern>& place)
{
    const int frames = tracks.front().frames();
    waves.beginBlock(place);
    if (!hasTracks()) {
        quietFrames = framesUntilRest;
        rest();
        if (isIn && settings.useSteps && place && frames > 0) {
            const StepPlace at = stepPlaceAt(*place, frames - 1);
            activeStepNow = stepIndexOf(at.now.phase, patternLength);
            wasInSong = true;
        }
        return;
    }
    for (int done = 0; done < frames; done += mostAtOnce)
        letThrough(tracks, place, done, std::min(mostAtOnce, frames - done));
}

void TremoloEffect::letThrough(
    const TrackBlocks& tracks, const std::optional<PlaceInPattern>& place, int start, int frames)
{
    if (!hasTracks()) {
        quietFrames = framesUntilRest;
        rest();
        return;
    }
    std::array<TremoloGains, mostAtOnce> changes; // What each frame gets on top, as a share of itself.
    for (int frame = 0; frame < frames; ++frame) {
        const TremoloGains now = place ? next(*place, start + frame) : nextWithoutSong(hasSound(tracks, start + frame));
        changes[static_cast<std::size_t>(frame)] = {now.left - 1, now.right - 1};
    }

    for (std::size_t track = 0; track < tracks.size(); ++track) {
        if (!isUsed(amountOf[track]))
            continue;
        const StereoBlock block = tracks[track].part(start, frames);
        for (std::size_t frame = 0; frame < block.left.size(); ++frame) {
            const float amount = amountOf[track].next();
            block.left[frame] = changed(block.left[frame], amount * changes[frame].left);
            block.right[frame] = changed(block.right[frame], amount * changes[frame].right);
        }
    }
}

bool TremoloEffect::hasSound(const TrackBlocks& tracks, int frame) const
{
    const auto at = static_cast<std::size_t>(frame);
    for (std::size_t track = 0; track < tracks.size(); ++track) // On Master, only the first one has samples.
        if (isUsed(amountOf[track]) && (tracks[track].left[at] != 0 || tracks[track].right[at] != 0))
            return true;
    return false;
}

/// What each side of a sound that goes through is multiplied by, while the song plays.
TremoloGains TremoloEffect::next(const PlaceInPattern& place, int frame)
{
    if (settings.useSteps)
        return nextSteps(place, frame);
    const double ticksPerFrame = place.ticks.perFrame();
    // Backwards too, a wave is loud from its beat on. Or a sharp one would cut off the note there.
    const double way = place.direction == PlayDirection::forwards ? 1 : -1;
    const auto momentOf = [&](const RoundsInSong::Moment& moment) {
        return Moment{.share = way * moment.share, .frames = moment.ticks / ticksPerFrame};
    };
    const RoundsInSong::Place at = waves.at(place, frame);
    const Moment now = momentOf(at.now);
    const TremoloWave wave = nextWave();
    TremoloGains aim = gainsAt(now, wave);
    if (at.over != 0 && at.next) { // When the song ends, the wave goes on.
        const TremoloGains after = gainsAt(momentOf(*at.next), wave);
        const auto over = static_cast<float>(at.over);
        aim = {std::lerp(aim.left, after.left, over), std::lerp(aim.right, after.right, over)};
    }
    moveGains(aim);
    shareNext = withoutWholes(now.share + 1 / now.frames);
    quietFrames = 0;
    return gains;
}

/// The same while the song stands still.
TremoloGains TremoloEffect::nextWithoutSong(bool isHeard)
{
    if (settings.useSteps)
        return nextStepsWithoutSong(isHeard);
    const Moment now{.share = shareNext, .frames = settings.sync ? settings.steps.of(stepFrames) : length.frames};
    moveGains(gainsAt(now, nextWave()));
    shareNext = withoutWholes(now.share + 1 / now.frames);
    quietFrames = isHeard ? 0 : std::min(quietFrames + 1, framesUntilRest);
    if (isAtRest())
        rest();
    return gains;
}

TremoloGains TremoloEffect::nextSteps(const PlaceInPattern& place, int frame)
{
    const StepPlace at = stepPlaceAt(place, frame);
    const TremoloWave wave = nextWave();
    const auto gainsOf = [&](const StepMoment& moment) {
        return gainsInSteps(wave, activeSteps(), moment.phase, secondsOfTurn * sampleRate / moment.frames);
    };
    TremoloGains aim = gainsOf(at.now);
    if (at.over != 0 && at.next) {
        const TremoloGains after = gainsOf(*at.next);
        const auto over = static_cast<float>(at.over);
        aim = {std::lerp(aim.left, after.left, over), std::lerp(aim.right, after.right, over)};
    }
    moveGains(aim);
    stepPhaseNext = wrapStepPhase(at.now.phase + 1.0 / at.now.frames, patternLength);
    activeStepNow = stepIndexOf(at.now.phase, patternLength);
    wasInSong = true;
    quietFrames = 0;
    return gains;
}

TremoloGains TremoloEffect::nextStepsWithoutSong(bool isHeard)
{
    const double frames = settings.sync ? settings.steps.of(stepFrames) : length.frames;
    const double phase = stepPhaseNext;
    moveGains(gainsInSteps(nextWave(), activeSteps(), phase, secondsOfTurn * sampleRate / frames));
    stepPhaseNext = wrapStepPhase(phase + 1.0 / frames, patternLength);
    quietFrames = isHeard ? 0 : std::min(quietFrames + 1, framesUntilRest);
    if (isAtRest())
        rest();
    else
        activeStepNow = wasInSong ? -1 : stepIndexOf(phase, patternLength);
    return gains;
}

TremoloEffect::StepPlace TremoloEffect::stepPlaceAt(const PlaceInPattern& place, int frame) const
{
    const double ticksPerFrame = place.ticks.perFrame();
    const double way = place.direction == PlayDirection::forwards ? 1.0 : -1.0;
    if (!settings.sync) {
        const RoundsInSong::Place at = waves.at(place, frame);
        const auto toStep = [&](const RoundsInSong::Moment& moment) {
            return StepMoment{.phase = way * (static_cast<double>(moment.number) + moment.share),
                .frames = moment.ticks / ticksPerFrame};
        };
        return {.now = toStep(at.now),
            .next = at.next ? std::optional(toStep(*at.next)) : std::nullopt,
            .over = at.over};
    }

    constexpr int twelfthsInStep = StepLength::twelfthsInStep;
    const int stepTwelfths = length.twelfths;
    const int ofFirstBeat = lineOfEntry(0, place.direction) * twelfthsInStep;
    const auto momentAt = [&](const PatternStart& start, int step, double tick) {
        const auto stepBegins = static_cast<double>(stepStartTick(step, place.shuffle));
        const double stepTicks = static_cast<double>(stepStartTick(step + 1, place.shuffle)) - stepBegins;
        const double inStep = twelfthsInStep * (tick - stepBegins) / stepTicks;
        const int twelfth = step * twelfthsInStep + std::clamp(static_cast<int>(inStep), 0, twelfthsInStep - 1);
        const std::int64_t totalTwelfth = start.steps * twelfthsInStep + twelfth;
        const std::int64_t stepIndex = timesIn(totalTwelfth - ofFirstBeat, stepTwelfths);
        const int beatInPattern =
            static_cast<int>(stepIndex * stepTwelfths + ofFirstBeat - start.steps * twelfthsInStep);
        const double begins = tickOfTwelfth(beatInPattern, place.shuffle);
        const double ticks = tickOfTwelfth(beatInPattern + stepTwelfths, place.shuffle) - begins;
        return StepMoment{.phase = way * (static_cast<double>(stepIndex) + (tick - begins) / ticks),
            .frames = ticks / ticksPerFrame};
    };

    const double tick = place.tickAt(frame);
    const StepMoment now = momentAt(place.start, place.step, tick);
    const int exit = lineOfExit(place.step, place.direction);
    const bool isContinuous = place.nextStep
        && place.start.steps + exit == place.nextStart.steps + lineOfEntry(*place.nextStep, place.direction);
    if (place.goesOn || isContinuous)
        return {.now = now, .next = now};
    auto begins = static_cast<double>(tickOfEntry(place.step, place.shuffle, place.direction));
    const auto ends = static_cast<double>(stepStartTick(exit, place.shuffle));
    const double most = secondsOfTurn * sampleRate * ticksPerFrame;
    begins = ends + std::clamp(begins - ends, -most, most);
    StepPlace result{.now = now, .next = std::nullopt, .over = sCurve((tick - begins) / (ends - begins))};
    if (place.nextStep) {
        const auto entry = static_cast<double>(tickOfEntry(*place.nextStep, place.shuffle, place.direction));
        result.next = momentAt(place.nextStart, *place.nextStep, entry);
    }
    return result;
}

std::span<const float> TremoloEffect::activeSteps() const
{
    return std::span<const float>(stepLevels).first(static_cast<std::size_t>(patternLength));
}

/// The wave waits at its beginning, so that the next key is loud at once.
void TremoloEffect::rest()
{
    shareNext = 0;
    stepPhaseNext = 0;
    activeStepNow = -1;
    wasInSong = false;
    jumps = true;
}

TremoloWave TremoloEffect::nextWave()
{
    return {.depth = static_cast<double>(depth.next()),
        .shape = static_cast<double>(shape.next()),
        .stereo = static_cast<double>(stereo.next())};
}

TremoloGains TremoloEffect::gainsAt(const Moment& moment, const TremoloWave& wave) const
{
    return gainsInWave(wave, moment.share, secondsOfTurn * sampleRate / moment.frames);
}

void TremoloEffect::moveGains(const TremoloGains& aim)
{
    const auto moved = [&](float gain, float to) {
        return jumps || std::abs(to - gain) <= mostPerFrame ? to : gain + std::copysign(mostPerFrame, to - gain);
    };
    gains = {moved(gains.left, aim.left), moved(gains.right, aim.right)};
    jumps = false;
}

} // namespace iconsequence
