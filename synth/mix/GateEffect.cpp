#include "synth/mix/GateEffect.h"

#include "synth/mix/Headroom.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <span>

namespace iconsequence {

namespace {

constexpr double moveSeconds = 0.02;  // As for a fader.
constexpr float quietShare = 0.5f;    // 6 dB lower, so that a sound close to the threshold does not make it chatter.
constexpr float loudestSound = 1e12f; // As for a compressor.

/// Whether any of a track goes through.
bool isUsed(const SmoothGain& amount)
{
    return !amount.isStill() || amount.now() != 0;
}

float gainOf(float decibels)
{
    constexpr float octavesPerDecibel = 0.16609640f;
    return std::exp2(octavesPerDecibel * decibels);
}

/// The louder side. A broken sample, also one that is not a number, must not open a door.
float levelOf(float left, float right)
{
    const float level = std::max(std::abs(left), std::abs(right));
    return level < loudestSound ? level : 0.0f;
}

/// From 0 to 1 without a corner at either end.
float curve(float way)
{
    return way * way * (3 - 2 * way);
}

/// The lowest, for something that is not a number.
template <typename Setting>
void holdInRange(HeardValue& value)
{
    constexpr auto lowest = static_cast<float>(Setting::lowest);
    constexpr auto highest = static_cast<float>(Setting::highest);
    value.now = std::min(std::max(lowest, value.now), highest);
}

/// Wherever a setting comes from, a wrong one must not make a door jump or stand still for good.
HeardGate withinRanges(HeardGate gate)
{
    holdInRange<GateThreshold>(gate.threshold);
    holdInRange<GateAttack>(gate.attack);
    holdInRange<GateHold>(gate.hold);
    holdInRange<GateRelease>(gate.release);
    return gate;
}

} // namespace

GateEffect::GateEffect(double sampleRateToUse) : GateEffect(sampleRateToUse, fullLevel) {}

GateEffect::GateEffect(double sampleRateToUse, float levelOfZero)
    : sampleRate(sampleRateToUse)
    , moveFrames(static_cast<int>(moveSeconds * sampleRateToUse))
{
    zeroDecibels.fill(levelOfZero);
    set(settings);
}

void GateEffect::follow(const HeardGate& gate, const Amounts& amounts)
{
    if (gate != settings)
        set(gate);
    if (!isAnyUsed()) // Nobody can hear a jump.
        arrive();
    moveTo(amounts);
    isIn = true;
}

void GateEffect::leave()
{
    isIn = false;
    moveTo({});
}

void GateEffect::moveTo(const Amounts& amounts)
{
    for (std::size_t track = 0; track < amounts.size(); ++track) {
        const bool comesIn = !isUsed(amountOf[track]) && amounts[track].now != 0;
        if (comesIn && !isNew)
            doors[track] = {.way = 1, .opens = true}; // What sounds already must not dip while the door opens.
        if (isNew)
            amountOf[track].jumpTo(amounts[track].now);
        else if (isIn)
            amountOf[track].follow(amounts[track], moveFrames);
        else // Also when the amount slides, because the whole way there is more than one piece of a slide.
            amountOf[track].moveTo(amounts[track].now, moveFrames);
    }
    isNew = false;
}

void GateEffect::arrive()
{
    threshold.arrive();
    for (SmoothGain& amount : amountOf)
        amount.arrive();
}

void GateEffect::set(const HeardGate& wanted)
{
    settings = wanted;
    const HeardGate gate = withinRanges(wanted);
    threshold.follow(gate.threshold, moveFrames);
    // The others count at once. Each door goes on from where it is, so nothing jumps.
    const auto framesOf = [&](HeardValue milliseconds) {
        return static_cast<double>(milliseconds.now) * sampleRate / 1000;
    };
    attackStep = static_cast<float>(1 / framesOf(gate.attack));
    holdFrames = static_cast<int>(framesOf(gate.hold));
    releaseStep = static_cast<float>(1 / framesOf(gate.release));
}

void GateEffect::letThrough(const TrackBlocks& tracks, Opening* shown)
{
    const int frames = tracks.front().frames();
    for (int done = 0; done < frames && isAnyUsed(); done += mostAtOnce) {
        const int count = std::min(mostAtOnce, frames - done);
        const Frames thresholds = nextThresholds(count);
        for (std::size_t track = 0; track < tracks.size(); ++track)
            if (isUsed(amountOf[track]))
                letThrough(tracks[track].part(done, count), track, thresholds);
        if (shown != nullptr) {
            shown->last = opening();
            shown->most = std::max(shown->most, shown->last);
        }
    }
}

float GateEffect::opening() const
{
    float furthest = 0;
    for (std::size_t track = 0; track < doors.size(); ++track)
        if (isUsed(amountOf[track]))
            furthest = std::max(furthest, doors[track].way);
    return curve(furthest);
}

/// What a track has to be louder than in each frame, or its door does not open. As a share of its 0 dB.
GateEffect::Frames GateEffect::nextThresholds(int count)
{
    Frames shares{};
    if (threshold.isStill())
        shares.fill(gainOf(threshold.now()));
    else
        for (float& share : std::span(shares).first(static_cast<std::size_t>(count)))
            share = gainOf(threshold.next());
    return shares;
}

void GateEffect::letThrough(StereoBlock track, std::size_t number, const Frames& thresholds)
{
    SmoothGain& amount = amountOf[number];
    Door& door = doors[number];
    Frames changes{}; // What each frame gets on top, as a share of itself.
    for (std::size_t frame = 0; frame < track.left.size(); ++frame) {
        move(door, levelOf(track.left[frame], track.right[frame]), zeroDecibels[number] * thresholds[frame]);
        changes[frame] = amount.next() * (curve(door.way) - 1);
    }
    for (std::size_t frame = 0; frame < track.left.size(); ++frame) {
        if (changes[frame] == 0) // An infinite sample would not stay as it is, because 0 times that is no number.
            continue;
        for (float* sample : {&track.left[frame], &track.right[frame]}) // A door that moves makes a broken one silent.
            *sample = std::isfinite(*sample) ? *sample + changes[frame] * *sample : 0.0f;
    }
}

/// By one frame. When a track was turned down to 0, its line is 0, and silence must not count as louder than that.
void GateEffect::move(Door& door, float level, float line) const
{
    if (level > line)
        door.opens = true;
    if (level > quietShare * line)
        door.quietFrames = 0;
    else if (door.opens && ++door.quietFrames > holdFrames)
        door.opens = false;
    door.way = door.opens ? std::min(1.0f, door.way + attackStep) : std::max(0.0f, door.way - releaseStep);
}

void GateEffect::startAfresh()
{
    doors = {};
    threshold.arrive();
}

bool GateEffect::isAnyUsed() const
{
    return std::ranges::any_of(amountOf, isUsed);
}

bool GateEffect::isAtRest() const
{
    for (std::size_t track = 0; track < doors.size(); ++track)
        if (isUsed(amountOf[track]) && doors[track].way != 0)
            return false;
    return true;
}

void GateEffect::turnDown(const std::array<float, trackCount>& gains)
{
    std::ranges::transform(zeroDecibels, gains, zeroDecibels.begin(), std::multiplies{});
}

} // namespace iconsequence
