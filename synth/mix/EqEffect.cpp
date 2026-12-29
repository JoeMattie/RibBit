#include "synth/mix/EqEffect.h"
#include "synth/mix/Headroom.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <span>
#include <tuple>

namespace iconsequence {

namespace {

constexpr double moveSeconds = 0.02; // As for a fader.
constexpr std::size_t framesInStep = EqBandFilter::framesInStep;
using FewLanes = EqBandFilter::FewLanes;

/// Whether any of a track goes through.
bool goesThrough(const SmoothGain& amount)
{
    return !amount.isStill() || amount.now() != 0;
}

/// Looks at every sample, because the processor can then look at several at once.
bool hasNoSound(std::span<const float> samples)
{
    bool isAnything = false;
    for (const float sample : samples)
        isAnything |= sample != 0;
    return !isAnything;
}

/// Adds up what comes out of the EQ. `sound` is what each track is with all of it.
template <typename Frame>
void show(SoundToScreen screen, std::span<const Frame> sound, std::span<const Frame> shares)
{
    std::array<std::array<float, framesInStep>, 2> sides{};
    for (std::size_t frame = 0; frame < sound.size(); ++frame)
        for (std::size_t lane = 0; lane < sound[frame].size(); ++lane)
            sides[lane % 2][frame] += shares[frame][lane] * sound[frame][lane];
    screen.add(std::span(sides[0]).first(sound.size()), std::span(sides[1]).first(sound.size()));
}

} // namespace

EqEffect::EqEffect(double sampleRate)
    : EqEffect(sampleRate, fullLevel)
{
}

EqEffect::EqEffect(double sampleRate, float levelOfZero)
    : moveFrames(static_cast<int>(moveSeconds * sampleRate))
    , bands{EqBandFilter(0, sampleRate, levelOfZero), EqBandFilter(1, sampleRate, levelOfZero),
          EqBandFilter(2, sampleRate, levelOfZero), EqBandFilter(3, sampleRate, levelOfZero),
          EqBandFilter(4, sampleRate, levelOfZero)}
    , solo(sampleRate)
{
}

void EqEffect::follow(const HeardEq& eq, const Amounts& amounts)
{
    const bool isUnheard = !isInUse(); // So nobody can hear a jump.
    for (std::size_t number = 0; number < bands.size(); ++number) {
        if (isUnheard)
            bands[number].startAfresh();
        bands[number].follow(eq.bands[number], isUnheard);
    }
    const std::optional<HeardEqBand> soloed = eq.soloBand && *eq.soloBand < eq.bands.size()
        ? std::optional(eq.bands[*eq.soloBand])
        : std::nullopt;
    solo.follow(soloed, isUnheard);
    moveTo(amounts);
    isIn = true;
}

void EqEffect::leave()
{
    isIn = false;
    moveTo({});
}

void EqEffect::arrive()
{
    for (EqBandFilter& band : bands)
        band.arrive();
    solo.arrive();
    for (SmoothGain& amount : amountOf)
        amount.arrive();
}

void EqEffect::moveTo(const Amounts& amounts)
{
    for (std::size_t track = 0; track < amounts.size(); ++track) {
        if (isNew)
            amountOf[track].jumpTo(amounts[track].now);
        else if (isIn)
            amountOf[track].follow(amounts[track], moveFrames);
        else // Also when the amount slides, because the whole way there is more than one piece of a slide.
            amountOf[track].moveTo(amounts[track].now, moveFrames);
        isUsed[track] = isUsed[track] || goesThrough(amountOf[track]);
    }
    isNew = false;
}

void EqEffect::beginSteps()
{
    if (frameInStep != 0) {
        for (EqBandFilter& band : bands)
            band.cutStep(frameInStep);
        solo.cutStep(frameInStep);
    }
    frameInStep = 0;
}

void EqEffect::letThrough(const TrackBlocks& tracks, SoundToScreen screen, EqReaction* shown)
{
    const std::size_t frames = tracks.front().left.size();
    if (shown != nullptr)
        for (std::size_t number = 0; number < bands.size(); ++number)
            shown->most[number] = shown->last[number] = bands[number].reactionNow();
    if (!isInUse()) { // That stays so until follow() changes it, and an EQ that nobody uses must cost nothing.
        frameInStep = (frameInStep + frames) % framesInStep;
        return;
    }
    for (std::size_t done = 0; done < frames;) {
        if (frameInStep == 0)
            beginStep();
        const std::size_t count = std::min(framesInStep - frameInStep, frames - done);
        if (laneCount() == FewLanes{}.size())
            letThrough<FewLanes>(tracks, done, count, screen, shown);
        else
            letThrough<Lanes>(tracks, done, count, screen, shown);
        done += count;
        frameInStep = (frameInStep + count) % framesInStep;
    }
    if (shown != nullptr)
        for (std::size_t number = 0; number < bands.size(); ++number) {
            shown->last[number] = bands[number].reactionNow();
            shown->most[number] = std::max(shown->most[number], shown->last[number]);
        }
}

void EqEffect::beginStep()
{
    const std::size_t lanesBefore = laneCount();
    std::ranges::transform(amountOf, isUsed.begin(), goesThrough);
    const std::size_t lanes = std::max(lanesBefore, laneCount());
    Lanes usedLanes{};
    for (std::size_t track = 0; track < isUsed.size(); ++track)
        usedLanes[2 * track] = usedLanes[2 * track + 1] = isUsed[track] ? 1.0f : 0.0f;
    float liftAfter = 1;
    for (std::size_t number = bands.size(); number-- > 0;) {
        bands[number].beginStep(usedLanes, loudestIn, liftAfter, lanes);
        liftAfter *= bands[number].mostLift();
    }
    solo.beginStep(usedLanes, loudestIn, lanes);
    loudestIn.fill(0);
}

/// The frames lie in one step. All tracks go through together, because the processor can do the same for several values
/// at once. The one sound of Master or of four tracks is the first track, and with FewLanes nothing works on the others.
template <typename Frame>
void EqEffect::letThrough(
    const TrackBlocks& tracks, std::size_t start, std::size_t frames, SoundToScreen screen, EqReaction* shown)
{
    if (!isInUse())
        return;
    constexpr std::size_t lanes = std::tuple_size_v<Frame>;
    std::array<Frame, framesInStep> shares{};
    for (std::size_t track = 0; track < lanes / 2; ++track)
        if (isUsed[track])
            for (std::size_t frame = 0; frame < frames; ++frame)
                shares[frame][2 * track] = shares[frame][2 * track + 1] = amountOf[track].next();
    const bool staysAsItIs = wouldChangeNothing(tracks, start, frames);
    if (staysAsItIs && !screen.isWatched())
        return;

    std::array<Frame, framesInStep> dry{};
    for (std::size_t track = 0; track < lanes / 2; ++track)
        if (isUsed[track])
            for (std::size_t frame = 0; frame < frames; ++frame) {
                dry[frame][2 * track] = tracks[track].left[start + frame];
                dry[frame][2 * track + 1] = tracks[track].right[start + frame];
            }
    if (staysAsItIs)
        return show<Frame>(screen, std::span(dry).first(frames), std::span(shares).first(frames));
    for (std::size_t frame = 0; frame < frames; ++frame)
        for (std::size_t lane = 0; lane < lanes; ++lane)
            loudestIn[lane] = std::max(loudestIn[lane], std::abs(dry[frame][lane]));
    std::array<EqBandFilter::StereoFrame, framesInStep> incoming{};
    const bool anyListens = std::ranges::any_of(bands, &EqBandFilter::listens);
    if (anyListens)
        for (std::size_t frame = 0; frame < frames; ++frame)
            for (std::size_t lane = 0; lane < lanes; lane += 2) {
                incoming[frame][0] += shares[frame][lane] * dry[frame][lane];
                incoming[frame][1] += shares[frame][lane + 1] * dry[frame][lane + 1];
            }
    const auto heard = anyListens ? std::span<const EqBandFilter::StereoFrame>(incoming).first(frames)
                                  : std::span<const EqBandFilter::StereoFrame>{};
    std::array<Frame, framesInStep> wet = dry;
    for (std::size_t number = 0; number < bands.size(); ++number)
        if (bands[number].isAtWork())
            bands[number].letThrough(
                std::span(wet).first(frames), frameInStep, heard, shown != nullptr ? &shown->most[number] : nullptr);
    if (solo.isAtWork())
        solo.letThrough<Frame>(std::span<const Frame>(dry).first(frames), std::span(wet).first(frames), frameInStep);
    if (screen.isWatched())
        show<Frame>(screen, std::span(wet).first(frames), std::span(shares).first(frames));
    for (std::size_t frame = 0; frame < frames; ++frame)
        for (std::size_t lane = 0; lane < lanes; ++lane)
            wet[frame][lane] = dry[frame][lane] + shares[frame][lane] * (wet[frame][lane] - dry[frame][lane]);
    for (std::size_t track = 0; track < lanes / 2; ++track)
        if (isUsed[track])
            for (std::size_t frame = 0; frame < frames; ++frame) {
                tracks[track].left[start + frame] = wet[frame][2 * track];
                tracks[track].right[start + frame] = wet[frame][2 * track + 1];
            }
}

bool EqEffect::wouldChangeNothing(const TrackBlocks& tracks, std::size_t start, std::size_t frames) const
{
    if (std::ranges::none_of(bands, &EqBandFilter::isAtWork) && !solo.isAtWork())
        return true;
    if (!isAtRest())
        return false;
    for (std::size_t track = 0; track < tracks.size(); ++track)
        if (isUsed[track]
            && !(hasNoSound(tracks[track].left.subspan(start, frames))
                && hasNoSound(tracks[track].right.subspan(start, frames))))
            return false;
    return true;
}

/// Of the first few lanes or of all, whichever has every track in it that is in use.
std::size_t EqEffect::laneCount() const
{
    constexpr std::size_t few = std::tuple_size_v<FewLanes>;
    const auto others = std::span(isUsed).subspan(few / 2);
    return std::ranges::none_of(others, std::identity{}) ? few : std::tuple_size_v<Lanes>;
}

bool EqEffect::isInUse() const
{
    return std::ranges::any_of(isUsed, [](bool used) { return used; });
}

void EqEffect::turnDown(const std::array<float, trackCount>& gains)
{
    turnDown(gains, std::ranges::max(gains));
}

void EqEffect::turnDown(const std::array<float, trackCount>& gains, float overallGain)
{
    for (EqBandFilter& band : bands)
        band.turnDown(gains, overallGain);
    solo.turnDown(gains);
}

void EqEffect::startAfresh()
{
    for (EqBandFilter& band : bands)
        band.startAfresh();
}

bool EqEffect::isSilent() const
{
    return !isInUse() || (std::ranges::all_of(bands, &EqBandFilter::isSilent) && solo.isSilent());
}

bool EqEffect::isAtRest() const
{
    return !isInUse() || (std::ranges::all_of(bands, &EqBandFilter::isAtRest) && solo.isAtRest());
}

} // namespace iconsequence
