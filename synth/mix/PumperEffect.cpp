#include "synth/mix/PumperEffect.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <span>
#include <utility>

namespace iconsequence {

namespace {

constexpr double moveSeconds = 0.02;      // As for a fader.
constexpr double shortestJump = 0.004;    // From whole to silent, after whatever makes it jump.
constexpr double shortestWay = 0.006;     // Down or back. The S-curve is then as steep as such a jump.
constexpr double secondsAfterStop = 0.15; // A quicker return would sound like a bump in the last notes.
constexpr double secondsShown = 0.02; // Or a picture of a low note would show each of its waves.

bool isOpen(const SmoothGain& gain)
{
    return !gain.isStill() || gain.now() != 0;
}

/// Begins and ends slowly. The filters of the split take a few samples until a sound that comes in out of nothing is
/// there, and a straight way would let some of that be heard.
float softly(float way)
{
    return way * way * (3 - 2 * way);
}

/// Silence has no number of decibels, so it counts as 100. A gain can be a hair below 0 while Depth slides to 100%.
float decibelsBelowWhole(float gain)
{
    constexpr float quietest = 0.00001f;
    return std::clamp(-20 * std::log10(std::max(gain, quietest)), 0.0f, 100.0f);
}

/// The settings that make the form of a duck, and how deep it goes.
struct Shares {
    HeardValue depth;
    HeardValue attack;
    HeardValue hold;
    HeardValue release;
    HeardValue shape;
    HeardValue shift;
};

Shares sharesOf(const HeardPumper& pumper)
{
    return {.depth = shareOf(withinRange<PumperDepth>(pumper.depth)),
        .attack = shareOf(withinRange<PumperAttack>(pumper.attack)),
        .hold = shareOf(withinRange<PumperHold>(pumper.hold)),
        .release = shareOf(withinRange<PumperRelease>(pumper.release)),
        .shape = shareOf(withinRange<PumperShape>(pumper.shape)),
        .shift = shareOf(withinRange<PumperShift>(pumper.shift))};
}

/// What a sound that goes through is multiplied by.
float gainOf(float depth, double openness)
{
    return 1 - depth * static_cast<float>(1 - openness);
}

} // namespace

double opennessInRound(const PumperDuck& duck, double share, double shortest)
{
    const double sinceBeat = share - duck.shift;
    const double sinceDuck = sinceBeat - std::floor(sinceBeat); // Of a round, since the sound was all the way down.
    if (duck.customCurve != nullptr) {
        const double wrap = std::min(shortest, 0.5);
        if (wrap > 0 && sinceDuck >= 1.0 - wrap) {
            const double from = evaluatePumperCurve(*duck.customCurve, 1.0 - wrap);
            const double to = evaluatePumperCurve(*duck.customCurve, 0.0);
            return std::lerp(from, to, sCurve((sinceDuck - (1.0 - wrap)) / wrap));
        }
        return evaluatePumperCurve(*duck.customCurve, sinceDuck);
    }
    const double down = std::max(duck.attack, shortest);
    const double back = std::max(duck.release, shortest);
    const auto afterDuck = [&](double since) { return wayBack((since - duck.hold) / back, duck.shape); };

    if (sinceDuck < 1 - down)
        return afterDuck(sinceDuck);
    return afterDuck(1 - down) * sCurve((1 - sinceDuck) / down);
}

float gainInRound(const Pumper& pumper, double share, double shortest)
{
    const Shares all = sharesOf(asHeard(pumper));
    const PumperDuck duck{all.attack.now, all.hold.now, all.release.now, all.shape.now, all.shift.now,
        pumper.customCurve ? &*pumper.customCurve : nullptr};
    return gainOf(all.depth.now, opennessInRound(duck, share, shortest));
}

PumperEffect::PumperEffect(double sampleRateToUse)
    : sampleRate(sampleRateToUse)
    , moveFrames(static_cast<int>(moveSeconds * sampleRateToUse))
    , ducks(shortestWay * sampleRateToUse)
{
    curveBlend.jumpTo(1.0f);
    set(settings);
}

void PumperEffect::follow(const HeardPumper& pumper, const Amounts& amounts, double stepFramesNow)
{
    stepFrames = stepFramesNow;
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

bool PumperEffect::isUsed(std::size_t track) const
{
    return isOpen(amountOf[track]) || (isSplitUsed() && isOpen(insideOf[track]));
}

bool PumperEffect::hasTracks() const
{
    for (std::size_t track = 0; track < trackCount; ++track)
        if (isUsed(track))
            return true;
    return false;
}

void PumperEffect::set(const HeardPumper& wanted)
{
    if (wanted.customCurve != settings.customCurve) {
        previousCurve = settings.customCurve;
        curveBlend.jumpTo(0.0f);
        curveBlend.moveTo(1.0f, moveFrames);
    }
    settings = wanted;
    // These count at once, and the gain takes its way from where it is.
    rounds.follow({.sync = wanted.sync,
        .twelfths = wanted.steps.twelfths(),
        .frames = sampleRate / static_cast<double>(withinRange<PumperSpeed>(wanted.speed, 10).now)});
    const Shares shares = sharesOf(wanted);
    depth.follow(shares.depth, moveFrames);
    attack.follow(shares.attack, moveFrames);
    hold.follow(shares.hold, moveFrames);
    release.follow(shares.release, moveFrames);
    shape.follow(shares.shape, moveFrames);
    shift.follow(shares.shift, moveFrames);
    if (!hasSidechain())
        ducks.startAfresh();
    followBass(wanted.bassOnly);
}

void PumperEffect::followBass(HeardValue hertz)
{
    if (hertz.now > 0) {
        const HeardValue octaves{std::log2(withinRange<PumperBass>(hertz).now), hertz.slides};
        if (isSplitUsed())
            splitOctaves.follow(octaves, moveFrames);
        else
            splitOctaves.jumpTo(octaves.now);
    }
    split.moveTo(hertz.now > 0 ? 1.0f : 0.0f, moveFrames);
}

double PumperEffect::roundFrames() const
{
    if (!settings.sync)
        return sampleRate / static_cast<double>(withinRange<PumperSpeed>(settings.speed, 10).now);
    return settings.steps.of(stepFrames);
}

void PumperEffect::moveTo(const Amounts& amounts)
{
    for (std::size_t track = 0; track < amounts.size(); ++track) {
        const float isInside = amounts[track].now != 0 ? 1.0f : 0.0f;
        if (isNew || !isSplitUsed())
            insideOf[track].jumpTo(isInside);
        else
            insideOf[track].moveTo(isInside, moveFrames);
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
    for (SmoothGain* setting : {&depth, &attack, &hold, &release, &shape, &shift, &curveBlend, &split, &splitOctaves})
        setting->arrive();
    for (auto* tracks : {&amountOf, &insideOf})
        for (SmoothGain& track : *tracks)
            track.arrive();
    jumps = true;
    rounds.startAfresh();
}

void PumperEffect::letThrough(const TrackBlocks& tracks,
    const std::optional<PlaceInPattern>& place,
    Squash* shown,
    WatchedRound* shownRound,
    const Sidechains& sidechains,
    SoundToScreen screen)
{
    const int frames = tracks.front().frames();
    rounds.beginBlock(place);
    if (hasSidechain()) {
        ducks.beginBlock(sidechains, settings.sidechain.value(), roundFrames());
        const bool isHit = sidechains.notes.begin.test(static_cast<std::size_t>(settings.sidechain.value() - 1));
        if (shownRound != nullptr && isIn && isHit)
            shownRound->hit();
    }
    const bool isHeard = hasTracks();
    float lowest = 1;
    float last = 1;
    for (int done = 0; done < frames; done += mostAtOnce) {
        const int count = std::min(mostAtOnce, frames - done);
        if (shownRound != nullptr && isIn)
            showRound(*shownRound, place, done, count, loudestOf(tracks, done, count));
        letThrough(tracks, place, done, count, screen);
        if (shown == nullptr || !isIn)
            continue;
        last = isHeard ? gain : gainUnheard(place, done + count - 1);
        lowest = std::min(lowest, last); // Between two of these looks is less than a thousandth of a second.
    }
    if (!isIn && !hasTracks())
        ducks.startAfresh(); // Nobody will hear them.
    if (shown != nullptr && isIn)
        *shown = {.most = decibelsBelowWhole(lowest), .last = decibelsBelowWhole(last)};
}

void PumperEffect::letThrough(const TrackBlocks& tracks,
    const std::optional<PlaceInPattern>& place,
    int start,
    int frames,
    SoundToScreen screen)
{
    if (!hasTracks()) {
        gain = 1;
        jumps = true;
        turnDown({}); // What it still holds would be heard much later.
        if (hasSidechain())
            passUnheard(frames);
        return;
    }
    std::array<float, mostAtOnce> gainChanges{};
    for (int frame = 0; frame < frames; ++frame)
        gainChanges[static_cast<std::size_t>(frame)] = next(place, start + frame) - 1;
    const auto changes = std::span<const float>(gainChanges).first(static_cast<std::size_t>(frames));

    ComingOut out{.isWatched = screen.isWatched()};
    if (isSplitUsed()) {
        letThroughSplit(tracks, start, changes, out);
    } else {
        turnDown({});
        letThroughWhole(tracks, start, changes, out);
    }
    screen.add(std::span(out.left).first(changes.size()), std::span(out.right).first(changes.size()));
}

/// `changes` is what happens to the sound in each frame.
void PumperEffect::letThroughWhole(
    const TrackBlocks& tracks, int start, std::span<const float> changes, ComingOut& out)
{
    for (std::size_t track = 0; track < tracks.size(); ++track) {
        if (!isUsed(track))
            continue;
        const StereoBlock block = tracks[track].part(start, static_cast<int>(changes.size()));
        for (std::size_t frame = 0; frame < changes.size(); ++frame) {
            const float amount = amountOf[track].next();
            if (out.isWatched) {
                const float share = amount * (1 + changes[frame]);
                out.left[frame] += share * block.left[frame];
                out.right[frame] += share * block.right[frame];
            }
            const float change = amount * changes[frame];
            block.left[frame] += change * block.left[frame];
            block.right[frame] += change * block.right[frame];
        }
    }
}

/// The same with Bass only, or on the way to it or back. `changes` is what happens to the bass in each frame.
void PumperEffect::letThroughSplit(
    const TrackBlocks& tracks, int start, std::span<const float> changes, ComingOut& out)
{
    SplitWay way{.changes = changes};
    for (std::size_t frame = 0; frame < changes.size(); ++frame) {
        const bool isSame = frame > 0 && splitOctaves.isStill();
        way.points[frame] = isSame ? way.points[frame - 1] : BassSplit::Point::at(splitOctaves.next(), sampleRate);
        way.shares[frame] = softly(split.next());
    }
    isRinging = false;
    for (std::size_t row = 0; row < splitOfRow.size(); ++row) {
        letRowThrough(row, tracks, start, way, out);
        isRinging = isRinging || !splitOfRow[row].isSilent();
    }
}

void PumperEffect::letRowThrough(
    std::size_t row, const TrackBlocks& tracks, int start, const SplitWay& way, ComingOut& out)
{
    BassSplit& splitNow = splitOfRow[row];
    const std::size_t frames = way.changes.size();
    std::array<Lanes, mostAtOnce> sounds{}, amounts{}, insides{};
    std::array<bool, laneCount> isLaneUsed{}; // From here on. A track can have left at the end.
    for (std::size_t lane = 0; lane < laneCount; lane += 2) {
        const std::size_t track = row * tracksInRow + lane / 2;
        if (!isUsed(track))
            continue; // Without a share, the split forgets what these lanes still hold.
        isLaneUsed[lane] = isLaneUsed[lane + 1] = true;
        const StereoBlock block = tracks[track].part(start, static_cast<int>(frames));
        for (std::size_t frame = 0; frame < frames; ++frame) {
            sounds[frame][lane] = block.left[frame];
            sounds[frame][lane + 1] = block.right[frame];
            amounts[frame][lane] = amounts[frame][lane + 1] = amountOf[track].next();
            insides[frame][lane] = insides[frame][lane + 1] = way.shares[frame] * softly(insideOf[track].next());
        }
    }
    if (std::ranges::none_of(isLaneUsed, std::identity{})) {
        splitNow = {};
        return;
    }
    std::array<BassSplit::Parts, mostAtOnce> parts;
    splitNow.letThrough(std::span(sounds).first(frames), std::span(insides).first(frames),
        std::span(way.points).first(frames), std::span(parts).first(frames));
    for (std::size_t frame = 0; frame < frames; ++frame) {
        const Lanes before = sounds[frame];
        const float share = way.shares[frame];
        Lanes notDucked;
        Lanes after;
        for (std::size_t lane = 0; lane < laneCount; ++lane) {
            const float ducking = before[lane] + share * (parts[frame].bass[lane] - before[lane]);
            notDucked[lane] = before[lane] + insides[frame][lane] * (parts[frame].both[lane] - before[lane]);
            after[lane] = notDucked[lane] + amounts[frame][lane] * way.changes[frame] * ducking;
        }
        sounds[frame] = after;
        if (!out.isWatched)
            continue;
        for (std::size_t lane = 0; lane < laneCount; ++lane) {
            // Without the share that goes past the pumper.
            const float comesOut = after[lane] - (1 - amounts[frame][lane]) * notDucked[lane];
            (lane % 2 == 0 ? out.left : out.right)[frame] += comesOut;
        }
    }
    for (std::size_t lane = 0; lane < laneCount; ++lane) {
        if (!isLaneUsed[lane])
            continue;
        const std::size_t track = row * tracksInRow + lane / 2;
        const StereoBlock block = tracks[track].part(start, static_cast<int>(frames));
        const std::span<float> side = lane % 2 == 0 ? block.left : block.right;
        for (std::size_t frame = 0; frame < frames; ++frame)
            side[frame] = sounds[frame][lane];
    }
}

void PumperEffect::turnDown(const std::array<float, trackCount>& gains)
{
    if (!isRinging)
        return;
    isRinging = false;
    for (std::size_t row = 0; row < splitOfRow.size(); ++row) {
        for (std::size_t lane = 0; lane < laneCount; ++lane)
            splitOfRow[row].turnDown(lane, gains[row * tracksInRow + lane / 2]);
        isRinging = isRinging || !splitOfRow[row].isSilent();
    }
}

float PumperEffect::next(const std::optional<PlaceInPattern>& place, int frame)
{
    const float deep = depth.next();
    const PumperDuck duck{attack.next(), hold.next(), release.next(), shape.next(), shift.next(),
        settings.customCurve ? &*settings.customCurve : nullptr};
    const bool isBlending = !curveBlend.isStill();
    const double blend = isBlending ? static_cast<double>(curveBlend.next()) : 1.0;
    const PumperDuck previousDuck{duck.attack, duck.hold, duck.release, duck.shape, duck.shift,
        previousCurve ? &*previousCurve : nullptr};
    const bool hasEnded = !place && !hasSidechain();
    double open = 1;
    if (hasSidechain())
        open = ducks.next(duck, isBlending ? &previousDuck : nullptr, blend);
    else if (place)
        open = isBlending ? std::lerp(openness(*place, frame, previousDuck), openness(*place, frame, duck), blend)
                          : openness(*place, frame, duck);
    const float aim = gainOf(deep, open);
    const auto most = static_cast<float>(1 / ((hasEnded ? secondsAfterStop : shortestJump) * sampleRate));
    if (std::exchange(jumps, false) || std::abs(aim - gain) <= most)
        gain = aim;
    else
        gain += std::copysign(most, aim - gain);
    return gain;
}

/// The notes go on, for the picture and for a track that comes in later.
void PumperEffect::passUnheard(int frames)
{
    const PumperDuck duck{attack.now(), hold.now(), release.now(), shape.now(), shift.now(),
        settings.customCurve ? &*settings.customCurve : nullptr};
    for (int frame = 0; frame < frames; ++frame)
        openUnheard = ducks.next(duck);
}

/// The same for a picture while nothing goes through. No jump clicks then.
float PumperEffect::gainUnheard(const std::optional<PlaceInPattern>& place, int frame) const
{
    if (hasSidechain())
        return gainOf(depth.now(), openUnheard);
    const PumperDuck duck{attack.now(), hold.now(), release.now(), shape.now(), shift.now(),
        settings.customCurve ? &*settings.customCurve : nullptr};
    return place ? gainOf(depth.now(), openness(*place, frame, duck)) : 1.0f;
}

/// How far the sound is back, from 0 to 1. When the song ends, it goes over to all the way back, because it must not go
/// down for a beat that never comes.
double PumperEffect::openness(const PlaceInPattern& place, int frame, const PumperDuck& duck) const
{
    const RoundsInSong::Place at = rounds.at(place, frame);
    const double now = openness(place, at.now, duck);
    if (at.over == 0)
        return now;
    return std::lerp(now, at.next ? openness(place, *at.next, duck) : 1.0, at.over);
}

double PumperEffect::openness(
    const PlaceInPattern& place, const RoundsInSong::Moment& moment, const PumperDuck& duck) const
{
    return opennessInRound(duck, moment.share, shortestWay * sampleRate * place.ticks.perFrame() / moment.ticks);
}

/// Each track with its amount.
float PumperEffect::loudestOf(const TrackBlocks& tracks, int start, int frames) const
{
    float loudest = 0;
    for (std::size_t track = 0; track < tracks.size(); ++track)
        if (isOpen(amountOf[track]))
            loudest = std::max(loudest, amountOf[track].now() * tracks[track].part(start, frames).loudest());
    return loudest;
}

void PumperEffect::showRound(
    WatchedRound& shown, const std::optional<PlaceInPattern>& place, int start, int frames, float loudest)
{
    const auto fall = static_cast<float>(std::exp(-frames / (secondsShown * sampleRate)));
    loudnessShown = std::max(loudest, loudnessShown * fall);
    if (hasSidechain()) {
        const PumperDuck duck{attack.now(), hold.now(), release.now(), shape.now(), shift.now(),
            settings.customCurve ? &*settings.customCurve : nullptr};
        const auto share = ducks.shareOfRound(duck);
        return share ? shown.show(*share, roundFrames() / sampleRate, loudnessShown) : shown.standStill();
    }
    if (!place)
        return shown.standStill();
    const RoundsInSong::Moment now = rounds.at(*place, start + frames - 1).now;
    shown.show(now.share, now.ticks / (place->ticks.perFrame() * sampleRate), loudnessShown);
}

} // namespace iconsequence
