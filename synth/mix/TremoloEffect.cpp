#include "synth/mix/TremoloEffect.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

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
        .steps = static_cast<int>(std::lround(withinRange<TremoloSteps>(wanted.steps).now)),
        .frames = sampleRate / static_cast<double>(withinRange<TremoloSpeed>(wanted.speed, 10).now)};
    waves.follow(length);
    depth.follow(shareOf(withinRange<TremoloDepth>(wanted.depth)), moveFrames);
    shape.follow(shareOf(withinRange<TremoloShape>(wanted.shape)), moveFrames);
    stereo.follow(shareOf(withinRange<TremoloStereo>(wanted.stereo)), moveFrames);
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
    const Moment now{.share = shareNext, .frames = length.sync ? length.steps * stepFrames : length.frames};
    moveGains(gainsAt(now, nextWave()));
    shareNext = withoutWholes(now.share + 1 / now.frames);
    quietFrames = isHeard ? 0 : std::min(quietFrames + 1, framesUntilRest);
    if (isAtRest())
        rest();
    return gains;
}

/// The wave waits at its beginning, so that the next key is loud at once.
void TremoloEffect::rest()
{
    shareNext = 0;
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
