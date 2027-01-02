#include "synth/mix/DistortionEffect.h"

#include "synth/mix/Headroom.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace iconsequence {

namespace {

constexpr double defaultSweetSpotHz = 525.0;
constexpr double secondsUntilRest = 0.2;
constexpr double maxRollOctavesPerSecond = 300.0;

HeardValue octavesOf(HeardValue sweetSpot)
{
    constexpr auto usual = static_cast<float>(Distortion{}.sweetSpot.value());
    const HeardValue hertz = withinRange<DistortionSweetSpot>(sweetSpot);
    return {std::log2(hertz.now / usual), hertz.slides};
}

double withoutWholes(double share)
{
    return share - std::floor(share);
}

} // namespace

void DistortionEffect::clearShots()
{
    count = 0;
    hits = {};
    for (auto& lane : lanes) {
        lane.envelope = 0;
        lane.hold = 0;
        lane.hits = 0;
    }
}

void DistortionEffect::launch(std::size_t track, int delay, float strength)
{
    std::size_t slot = count;
    if (count < balls.size()) {
        ++count;
    } else {
        // Prefer the quietest rebound. Pending shots and balls on the rail still have their full swing ahead.
        const auto weakest = std::ranges::min_element(balls, {}, [](const PinballTrajectory& ball) {
            return ball.yStart == 0 ? 4.0f + ball.strength : std::abs(ball.yStart);
        });
        if (weakest->bounceIndex == 0 && weakest->strength >= strength)
            return;
        std::move(weakest + 1, balls.end(), weakest);
        slot = count - 1;
    }
    balls[slot] = {.track = track, .framesUntil = delay, .strength = strength};
    lanes[track].hold = delay + static_cast<int>(0.025 * sampleRate);
}

std::array<float, trackCount> DistortionEffect::advanceShots(double dt, float maxOctaves, double seconds)
{
    std::array<float, trackCount> offsets{};
    for (std::size_t i = 0; i < count;) {
        auto& ball = balls[i];
        if (ball.framesUntil > 0) {
            --ball.framesUntil;
            ++i;
            continue;
        }
        if (ball.arcSeconds == 0)
            ball.shoot(maxOctaves, seconds);
        const int before = ball.bounceIndex;
        const auto bumper = ball.bumper();
        offsets[ball.track] += ball.step(dt, seconds);
        if (before != ball.bounceIndex) {
            if (ball.yStart == 0) {
                balls[i] = balls[--count];
                continue;
            }
            ++hits[bumper];
            ++lanes[ball.track].hits;
        }
        ++i;
    }
    return offsets;
}

DistortionEffect::DistortionEffect(double sampleRateToUse) : DistortionEffect(sampleRateToUse, fullLevel) {}

DistortionEffect::DistortionEffect(double sampleRateToUse, float levelOfZero, bool fadesIn)
    : sampleRate(sampleRateToUse)
    , initialZeroDecibels(levelOfZero)
    , framesUntilRest(static_cast<int>(secondsUntilRest * sampleRateToUse))
    , mostRollOctPerFrame(static_cast<float>(maxRollOctavesPerSecond / sampleRateToUse))
    , way(sampleRateToUse, levelOfZero)
    , quietFrames(framesUntilRest)
    , peakDecay(static_cast<float>(std::exp(-1.0 / (0.012 * sampleRate))))
{
    gain.jumpTo(settings.gain.now);
    bass.jumpTo(settings.bass.now);
    treble.jumpTo(settings.treble.now);
    scoop.jumpTo(settings.scoop.now);
    sweetSpot.jumpTo(octavesOf(settings.sweetSpot).now);
    volume.jumpTo(settings.volume.now);
    magic.jumpTo(settings.magic.now);
    ballBlend.jumpTo(settings.ball == Distortion::Ball::shoot ? 1.0f : 0.0f);
    roundLength = {.sync = settings.sync,
        .twelfths = settings.steps.twelfths(),
        .frames = sampleRate / static_cast<double>(withinRange<DistortionSpeed>(settings.speed, 10).now)};
    rounds.follow(roundLength);
    updateSettled();
    if (fadesIn)
        way.leave();
}

void DistortionEffect::follow(const HeardDistortion& wanted, const Amounts& amounts, double stepFramesNow)
{
    stepFrames = stepFramesNow >= 1 ? stepFramesNow : 1;
    if (wanted != settings) {
        settings = wanted;
        const int frames = way.framesOfMove();
        gain.follow(withinRange<DistortionGain>(wanted.gain), frames);
        bass.follow(withinRange<DistortionBass>(wanted.bass), frames);
        treble.follow(withinRange<DistortionTreble>(wanted.treble), frames);
        scoop.follow(withinRange<DistortionScoop>(wanted.scoop), frames);
        sweetSpot.follow(octavesOf(wanted.sweetSpot), frames);
        volume.follow(withinRange<DistortionVolume>(wanted.volume, 2), frames);
        magic.follow(withinRange<DistortionMagic>(wanted.magic), frames);
        ballBlend.moveTo(wanted.ball == Distortion::Ball::shoot ? 1.0f : 0.0f, frames);
        roundLength = {.sync = wanted.sync,
            .twelfths = wanted.steps.twelfths(),
            .frames = sampleRate / static_cast<double>(withinRange<DistortionSpeed>(wanted.speed, 10).now)};
        rounds.follow(roundLength);
    }
    if (!isAnyUsed())
        arrive();
    for (std::size_t track = 0; track < trackCount; ++track)
        lanes[track].routed = amounts[track].now > 0;
    way.follow(amounts);
}

void DistortionEffect::leave()
{
    way.leave();
}

void DistortionEffect::arrive()
{
    for (SmoothGain* value : {&gain, &bass, &treble, &scoop, &sweetSpot, &volume, &magic, &ballBlend})
        value->arrive();
    updateSettled();
    rollJumps = true;
    rounds.startAfresh();
    way.arrive();
}

void DistortionEffect::startAfresh()
{
    rounds.startAfresh();
    freePhase = 0;
    rollOct = 0;
    rollJumps = true;
    quietFrames = framesUntilRest;
    clearShots();
}

bool DistortionEffect::isStill() const
{
    return gain.isStill() && bass.isStill() && treble.isStill() && scoop.isStill() && sweetSpot.isStill()
        && volume.isStill() && magic.isStill() && ballBlend.isStill();
}

double DistortionEffect::roundSeconds() const
{
    const double frames = settings.sync ? settings.steps.of(stepFrames) : roundLength.frames;
    return std::max(frames / sampleRate, 0.04);
}

void DistortionEffect::updateSettled()
{
    sweetSpotHz = defaultSweetSpotHz * std::exp2(static_cast<double>(sweetSpot.now()));
    settledApCoeff = way.rates().allPassCoeff(sweetSpotHz, 0.0f);
    constexpr std::array<float, trackCount> flatOctaves{};
    settled = way.rates().knobsFor(
        gain.now(), bass.now(), treble.now(), scoop.now(), sweetSpot.now(), volume.now(), magic.now(), flatOctaves);
    settled.apCoeff.fill(settledApCoeff);
}

bool DistortionEffect::hasSound(const TrackBlocks& tracks, int frame) const
{
    const auto at = static_cast<std::size_t>(frame);
    for (std::size_t track = 0; track < tracks.size(); ++track)
        if (!tracks[track].left.empty() && (tracks[track].left[at] != 0 || tracks[track].right[at] != 0))
            return true;
    return false;
}

float DistortionEffect::nextRoll(const std::optional<PlaceInPattern>& place, int frame, bool isHeard, float rollOctMax)
{
    float aim = 0;
    if (place) {
        const double waySign = place->direction == PlayDirection::forwards ? 1.0 : -1.0;
        const auto octAt = [&](const RoundsInSong::Moment& moment) {
            return rollOctMax * static_cast<float>(std::sin(2.0 * std::numbers::pi * waySign * moment.share));
        };
        const RoundsInSong::Place at = rounds.at(*place, frame);
        aim = octAt(at.now);
        if (at.over != 0 && at.next)
            aim = std::lerp(aim, octAt(*at.next), static_cast<float>(at.over));
        freePhase = withoutWholes(waySign * at.now.share + place->ticks.perFrame() / at.now.ticks);
        quietFrames = 0;
    } else {
        aim = rollOctMax * static_cast<float>(std::sin(2.0 * std::numbers::pi * freePhase));
        freePhase = withoutWholes(freePhase + 1.0 / (roundSeconds() * sampleRate));
        quietFrames = isHeard ? 0 : std::min(quietFrames + 1, framesUntilRest);
        if (quietFrames >= framesUntilRest) {
            freePhase = 0;
            rollOct = 0;
            rollJumps = true;
            return 0;
        }
    }
    if (rollJumps || std::abs(aim - rollOct) <= mostRollOctPerFrame)
        rollOct = aim;
    else
        rollOct += std::copysign(mostRollOctPerFrame, aim - rollOct);
    rollJumps = false;
    return rollOct;
}

void DistortionEffect::letThrough(
    const TrackBlocks& tracks, const std::optional<PlaceInPattern>& place, const Sidechains& sidechains)
{
    const int totalFrames = tracks.front().frames();
    if (totalFrames == 0)
        return;

    rounds.beginBlock(place);
    if (!isAnyUsed()) {
        clearShots();
        quietFrames = framesUntilRest;
        freePhase = 0;
        rollOct = 0;
        rollJumps = true;
        return;
    }

    if (settings.ball == Distortion::Ball::shoot) {
        for (std::size_t track = 0; track < trackCount; ++track) {
            const std::uint8_t vel = sidechains.notes.velocity[track];
            const auto destination = sidechains.notes.onBus ? 0 : track;
            if (vel > 0 && lanes[destination].routed)
                launch(destination, sidechains.framesLate, static_cast<float>(vel) / 127.0f);
        }
    }

    const double dt = 1.0 / sampleRate;
    const double roundSec = roundSeconds();
    int frameIndex = 0;

    const auto knobsOfNextFrame = [&] {
        const int frame = frameIndex++;
        if (!isStill()) {
            for (SmoothGain* value : {&gain, &bass, &treble, &scoop, &sweetSpot, &volume, &magic, &ballBlend})
                value->next();
            updateSettled();
        }
        const float magicShare = settled.magic;
        const float blend = ballBlend.now();
        const bool usesRoll = blend < 1.0f;
        const bool usesShoot = blend > 0.0f || settings.ball == Distortion::Ball::shoot;
        const float rollOctMax = 0.45f + 1.55f * magicShare;
        const float shootMaxOct = 0.6f + 1.7f * magicShare;

        const bool isHeard = !place && (!isSilent() || hasSound(tracks, frame));
        const float roll = usesRoll ? nextRoll(place, frame, isHeard, rollOctMax) : 0.0f;

        if (!usesShoot) {
            if (count != 0)
                clearShots();
            const float coeff = roll == 0.0f ? settledApCoeff : way.rates().allPassCoeff(sweetSpotHz, roll);
            settled.apCoeff.fill(coeff);
            return settled;
        }

        if (settings.ball == Distortion::Ball::shoot) {
            const auto at = static_cast<std::size_t>(frame);
            for (std::size_t track = 0; track < trackCount; ++track) {
                auto& lane = lanes[track];
                if (!lane.routed || tracks[track].left.empty())
                    continue;
                const float level = std::max(std::abs(tracks[track].left[at]), std::abs(tracks[track].right[at]));
                if (lane.hold > 0)
                    --lane.hold;
                else if (level > initialZeroDecibels * 0.6f && level > lane.envelope * 2.5f)
                    launch(track, 0, std::min(1.0f, level / initialZeroDecibels));
                lane.envelope += (level - lane.envelope) * (1 - peakDecay);
            }
        }
        const auto offsets = advanceShots(dt, shootMaxOct, roundSec);
        float prevOct = 0;
        bool hasPrev = false;
        for (std::size_t track = 0; track < trackCount; ++track) {
            const float shot = offsets[track] / std::sqrt(1.0f + 0.1f * offsets[track] * offsets[track]);
            const float oct = magicShare <= 1e-5f ? 0.0f : (blend == 1.0f ? shot : std::lerp(roll, shot, blend));
            if (oct == 0.0f) {
                settled.apCoeff[track] = settledApCoeff;
            } else if (hasPrev && oct == prevOct) {
                settled.apCoeff[track] = settled.apCoeff[track - 1];
            } else {
                settled.apCoeff[track] = way.rates().allPassCoeff(sweetSpotHz, oct);
            }
            prevOct = oct;
            hasPrev = true;
        }
        return settled;
    };
    way.letThrough(tracks, knobsOfNextFrame);
}

void DistortionEffect::turnDown(const std::array<float, trackCount>& gains)
{
    way.turnDown(gains);
}

void DistortionEffect::reset()
{
    *this = DistortionEffect(sampleRate, initialZeroDecibels);
}

bool DistortionEffect::isAnyUsed() const
{
    return way.isAnyUsed();
}

bool DistortionEffect::goesByPlace() const
{
    return isAnyUsed() && (!magic.isStill() || magic.now() > 0 || settings.ball == Distortion::Ball::shoot);
}

bool DistortionEffect::isSilent() const
{
    return way.isSilent();
}

bool DistortionEffect::isAtRest() const
{
    if (!isSilent())
        return false;
    if (!isAnyUsed())
        return true;
    if (count != 0)
        return false;
    if (magic.isStill() && magic.now() == 0)
        return true;
    if (ballBlend.isStill() && ballBlend.now() == 1.0f)
        return true;
    return quietFrames >= framesUntilRest;
}

std::uint32_t DistortionEffect::bumperHits(std::size_t track) const
{
    return lanes.at(track).hits;
}

PinballFrame DistortionEffect::pinballFrame() const
{
    using Leg = BallPosition::Leg;
    PinballFrame frame;
    if (!isAnyUsed() || settings.ball != Distortion::Ball::shoot)
        return frame;
    frame.hits = hits;
    for (std::size_t i = 0; i < count; ++i) {
        const auto& ball = balls[i];
        if (ball.arcSeconds == 0)
            continue;
        const auto leg = ball.bounceIndex == 0 ? Leg::rail : ball.yTarget == 0 ? Leg::drain : Leg::rebound;
        frame.balls[i] = {leg, ball.bumper(), static_cast<std::uint16_t>(ball.phase * 65535)};
    }
    return frame;
}

} // namespace iconsequence
