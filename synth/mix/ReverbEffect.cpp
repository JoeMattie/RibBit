#include "synth/mix/ReverbEffect.h"

#include "synth/mix/ShortFade.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <numbers>
#include <numeric>
#include <utility>

namespace iconsequence {

namespace {

constexpr double fadeSeconds = 0.02;
constexpr double shortestGap = 0.001;   // So that a stretch of samples can be worked out at once.
constexpr double longestGap = 1.5;      // Two steps at the slowest tempo and half speed.
constexpr float silence = 0.00001f;     // 100 dB down, where a voice ends, too.
constexpr float nearlyNothing = 1e-15f; // Even smaller numbers would take some computers much longer.

constexpr double swaySeconds = 0.0005;
constexpr double swayHertz = 0.7; // With that depth a tone moves by 2 cents at most.

constexpr double turnRadians = 0.15;
constexpr std::array turnHertz{0.1, 0.127};
constexpr double turnFadeSeconds = 1;
constexpr int framesPerStretch = 64; // The way in between is so short that a straight line is as good as the round one.

constexpr double octavesInLength = 6; // How far a sound rises at 100% while it rings, if nothing took its tones away.

// For the longest reverb, in milliseconds. A shorter one has the same pattern in less time. No time is a multiple of
// another one, because echoes that meet again and again would ring like metal.
constexpr std::array roundTimes{21.13, 23.17, 27.61, 25.37, 32.83, 30.11, 35.89, 39.23, 42.71, 46.61, 55.49, 50.87,
    66.07, 60.53, 72.19, 78.79};
constexpr std::array entranceTimes{0.31, 1.13, 3.71, 2.39, 5.03, 6.79, 9.67, 8.11, 11.57, 12.83, 15.91, 14.29, 17.47,
    18.89, 22.03, 20.51};

constexpr float shareOfEight = 0.35355339f; // The sum of eight different sounds is then as loud as one of them.

/// With these, a sound that comes in everywhere at once goes to all sixteen with the same strength.
constexpr Sixteen signs{1, 1, 1, -1, 1, 1, 1, -1, 1, 1, 1, -1, -1, -1, -1, 1};

using Times = ReadLines::Times;

int framesFor(double seconds, double sampleRate)
{
    return std::max(1, static_cast<int>(std::lround(seconds * sampleRate)));
}

Times timesFor(const std::array<double, 16>& pattern, double scale, double gapSeconds, double sampleRate)
{
    Times times{};
    std::ranges::transform(pattern, times.begin(),
        [&](double milliseconds) { return framesFor(gapSeconds + scale * milliseconds / 1000, sampleRate); });
    return times;
}

double longestOf(const std::array<double, 16>& pattern)
{
    return std::ranges::max(pattern) / 1000;
}

/// The share of the way to each new sample that a filter goes which turns down what is above this.
float shareFor(double hertz, double sampleRate)
{
    return static_cast<float>(1 - std::exp(-2 * std::numbers::pi * hertz / sampleRate));
}

struct Damping {
    Sixteen shareOfNew{};
    Sixteen shareOfOld{};
    double energyKept = 0; ///< In one round, on average.
};

/// Each round takes away as much as belongs to its time. At `highCut` it takes twice as much, so that high tones end
/// sooner, as in a real room.
Damping dampingFor(const Times& times, double highCut, double framesOfLength, double sampleRate)
{
    const double turn = std::cos(2 * std::numbers::pi * std::min(0.5, highCut / sampleRate));
    Damping damping;
    for (std::size_t n = 0; n < times.size(); ++n) {
        const double gain = std::pow(10.0, -3 * times[n] / framesOfLength);
        const double lost = 1 - gain * gain;
        const double half = 1 - gain * gain * turn;
        const double smear = (half - std::sqrt(half * half - lost * lost)) / lost;
        damping.shareOfNew[n] = static_cast<float>(gain * (1 - smear));
        damping.shareOfOld[n] = static_cast<float>(smear);
        damping.energyKept += gain * gain / static_cast<double>(times.size());
    }
    return damping;
}

/// A shorter reverb is a smaller room.
double scaleFor(double milliseconds)
{
    return std::sqrt(milliseconds / ReverbLength::highest);
}

/// Lets each of them go into all of them, with the same strength, and changes nothing about the energy of the sum.
void mix(Sixteen& values)
{
    for (int stage = 0; stage < 4; ++stage) {
        Sixteen mixed;
        for (std::size_t n = 0; n < 8; ++n) {
            mixed[2 * n] = values[n] + values[n + 8];
            mixed[2 * n + 1] = values[n] - values[n + 8];
        }
        values = mixed;
    }
    for (float& value : values)
        value *= 0.25f;
}

} // namespace

void SmoothSixteen::follow(const Sixteen& target, bool slides, int frames)
{
    if (target == aim)
        return;
    aim = target;
    framesLeft = slides ? std::max(framesLeft, framesPerSlide) : frames;
    for (std::size_t n = 0; n < aim.size(); ++n)
        step[n] = (aim[n] - current[n]) / static_cast<float>(framesLeft);
}

void SmoothSixteen::arrive()
{
    current = aim;
    framesLeft = 0;
}

const Sixteen& SmoothSixteen::next()
{
    if (framesLeft > 0) {
        if (--framesLeft == 0)
            current = aim;
        else
            for (std::size_t n = 0; n < current.size(); ++n)
                current[n] += step[n];
    }
    return current;
}

Sway::Sway(double sampleRate)
    : depth(swaySeconds / 2 * sampleRate)
    , turnSine(std::sin(2 * std::numbers::pi * swayHertz / sampleRate))
    , turnCosine(std::cos(2 * std::numbers::pi * swayHertz / sampleRate))
{
}

int Sway::mostFrames(double sampleRate)
{
    return static_cast<int>(std::ceil(swaySeconds * sampleRate)) + 1;
}

void Sway::restart()
{
    sine = 0;
    cosine = 1;
}

void Sway::hold(int fadeFrames)
{
    stands = true;
    shareOfWhole.moveTo(1, fadeFrames);
}

void Sway::goOn(int fadeFrames)
{
    stands = false;
    shareOfWhole.moveTo(0, fadeFrames);
}

void Sway::next(Block& more, int frames)
{
    for (std::size_t frame = 0; frame < static_cast<std::size_t>(frames); ++frame) {
        // When one goes up another one goes down, so that all together stay in tune.
        const std::array now{1 + sine, 1 + cosine, 1 - sine, 1 - cosine};
        const double share = shareOfWhole.next();
        for (std::size_t n = 0; n < now.size(); ++n) {
            double place = depth * now[n];
            if (share > 0)
                place += share * (std::round(place) - place);
            more[frame][n] = static_cast<float>(place);
        }
        if (stands || share > 0) // Moves on only once it is back off the rounded place, or rounding could jump.
            continue;
        const double before = sine;
        sine = before * turnCosine + cosine * turnSine;
        cosine = cosine * turnCosine - before * turnSine;
    }
}

SlowTurns::SlowTurns(double sampleRate) : fadeFrames(static_cast<int>(turnFadeSeconds * sampleRate))
{
    for (std::size_t n = 0; n < angles.size(); ++n)
        angles[n].swayPerStretch = 2 * std::numbers::pi * turnHertz[n] * framesPerStretch / sampleRate;
}

void SlowTurns::restart()
{
    for (Angle& angle : angles)
        angle = {.swayPerStretch = angle.swayPerStretch};
    framesLeft = 0;
    depth.jumpTo(0);
}

bool SlowTurns::isOff() const
{
    const auto isBack = [](const Angle& angle) { return angle.radians == 0; };
    return depth.isStill() && depth.now() == 0 && framesLeft == 0 && std::ranges::all_of(angles, isBack);
}

void SlowTurns::setOut()
{
    for (Angle& angle : angles) {
        // From exactly there, so that what is rounded on the way never adds up.
        angle.sine = static_cast<float>(std::sin(angle.radians));
        angle.cosine = static_cast<float>(std::cos(angle.radians));
        angle.sway = std::remainder(angle.sway + angle.swayPerStretch, 2 * std::numbers::pi);
        angle.radians = turnRadians * static_cast<double>(depth.now()) * std::sin(angle.sway);
        angle.sineStep = (static_cast<float>(std::sin(angle.radians)) - angle.sine) / framesPerStretch;
        angle.cosineStep = (static_cast<float>(std::cos(angle.radians)) - angle.cosine) / framesPerStretch;
    }
    framesLeft = framesPerStretch;
}

void SlowTurns::turn(Sixteen& sounds)
{
    depth.next();
    if (framesLeft == 0) {
        if (isOff())
            return;
        setOut();
    }
    --framesLeft;
    for (std::size_t n = 0; n < 8; ++n) {
        const Angle& angle = angles[n % 2];
        const float sine = n % 4 < 2 ? angle.sine : -angle.sine;
        const float one = sounds[n];
        const float other = sounds[n + 8];
        sounds[n] = angle.cosine * one - sine * other;
        sounds[n + 8] = sine * one + angle.cosine * other;
    }
    for (Angle& angle : angles) {
        angle.sine += angle.sineStep;
        angle.cosine += angle.cosineStep;
    }
}

ReadLines::ReadLines(int lines, int longestTime, int framesOfFade)
    : lineCount(lines)
    , length(static_cast<int>(std::bit_ceil(static_cast<unsigned>(longestTime))))
    , fadeFrames(framesOfFade)
    , samples(std::make_unique<float[]>(static_cast<std::size_t>(lines) * static_cast<std::size_t>(length)))
{
}

void ReadLines::arrive()
{
    times = wanted;
    fadeLeft = 0;
}

int ReadLines::reach() const
{
    const int now = std::ranges::max(times);
    return fadeLeft > 0 ? std::max(now, std::ranges::max(timesBefore)) : now;
}

int ReadLines::prepare()
{
    if (fadeLeft == 0 && times != wanted) {
        timesBefore = times;
        times = wanted;
        fadeLeft = fadeFrames;
    }
    const int most = std::min(static_cast<int>(Block{}.size()), std::ranges::min(times));
    return fadeLeft > 0 ? std::min({most, fadeLeft, std::ranges::min(timesBefore)}) : most;
}

void ReadLines::read(Block& heard, int frames, const Sway::Block* sway)
{
    readAt(times, heard, frames, sway);
    if (fadeLeft == 0)
        return;
    Block before;
    readAt(timesBefore, before, frames, sway);
    for (std::size_t frame = 0; frame < static_cast<std::size_t>(frames); ++frame) {
        const float shareOfBefore = static_cast<float>(fadeLeft--) / static_cast<float>(fadeFrames);
        for (std::size_t n = 0; n < heard[frame].size(); ++n)
            heard[frame][n] += shareOfBefore * (before[frame][n] - heard[frame][n]);
    }
}

void ReadLines::readAt(const Times& places, Block& heard, int frames, const Sway::Block* sway) const
{
    for (int n = 0; n < 16; ++n) {
        const float* line = samples.get() + (n % lineCount) * length;
        const int time = places[static_cast<std::size_t>(n)];
        const int first = std::clamp(time - kept, 0, frames); // Nothing has been written before that.
        for (int frame = 0; frame < first; ++frame)
            heard[static_cast<std::size_t>(frame)][static_cast<std::size_t>(n)] = 0;
        for (int frame = first; frame < frames; ++frame)
            heard[static_cast<std::size_t>(frame)][static_cast<std::size_t>(n)] =
                line[(writeAt + frame - time) & (length - 1)];
    }
    if (sway)
        readMoving(places, heard, frames, *sway);
}

void ReadLines::readMoving(const Times& places, Block& heard, int frames, const Sway::Block& sway) const
{
    for (std::size_t which = 0; which < Sway::echoes.size(); ++which) {
        const std::size_t n = Sway::echoes[which];
        for (int frame = 0; frame < frames; ++frame) {
            const float more = sway[static_cast<std::size_t>(frame)][which];
            const int whole = static_cast<int>(more);
            const int time = places[n] + whole;
            const float later = sampleBefore(static_cast<int>(n), frame, time);
            const float earlier = sampleBefore(static_cast<int>(n), frame, time + 1);
            heard[static_cast<std::size_t>(frame)][n] = later + (more - static_cast<float>(whole)) * (earlier - later);
        }
    }
}

/// The sample that is this many frames older than one that is written `frame` frames from now.
float ReadLines::sampleBefore(int line, int frame, int time) const
{
    if (time > kept + frame)
        return 0;
    return samples[static_cast<std::size_t>(line * length + ((writeAt + frame - time) & (length - 1)))];
}

void ReadLines::write(const Block& newest, int frames)
{
    for (int n = 0; n < lineCount; ++n) {
        float* line = samples.get() + n * length;
        for (int frame = 0; frame < frames; ++frame)
            line[(writeAt + frame) & (length - 1)] =
                newest[static_cast<std::size_t>(frame)][static_cast<std::size_t>(n)];
    }
    writeAt = (writeAt + frames) & (length - 1);
    kept = std::min(kept + frames, length);
}

ReverbEffect::ReverbEffect(double sampleRateToUse)
    : sampleRate(sampleRateToUse)
    , fadeFrames(static_cast<int>(fadeSeconds * sampleRateToUse))
    , gateFrames(shortFadeFrames(sampleRateToUse))
    , entrance(2,
          framesFor(shortestGap + longestGap + longestOf(entranceTimes), sampleRateToUse),
          fadeFrames)
    , rounds(16, framesFor(longestOf(roundTimes), sampleRateToUse) + Sway::mostFrames(sampleRateToUse), fadeFrames)
    , sway(sampleRateToUse)
    , turns(sampleRateToUse)
    , octave(sampleRateToUse)
    , duck(sampleRateToUse)
{
    gate.jumpTo(1);
    set(settings, 0);
    arrive();
}

void ReverbEffect::follow(const HeardReverb& reverb, double stepFrames)
{
    const double newGap = gapOf(reverb, stepFrames);
    if (reverb != settings || newGap != gap)
        set(reverb, newGap);
    duck.follow(reverb.duck, isSilent());
    if (!isSilent())
        return;
    arrive();
    if (isHeld || blockedFramesLeft == 0) // It must not jump open in the middle of a tone, or that would click.
        gate.arrive();
}

double ReverbEffect::gapOf(const HeardReverb& reverb, double stepFrames) const
{
    if (!reverb.gapSync)
        return reverb.gap.now / 1000.0;
    return std::min(reverb.gapSteps.now / 10.0 * stepFrames / sampleRate, longestGap);
}

void ReverbEffect::set(const HeardReverb& reverb, double newGap)
{
    const HeardReverb before = std::exchange(settings, reverb);
    const bool wasHeld = std::exchange(isHeld, reverb.isFrozen && reverb.isOn);
    gap = newGap;
    if (isHeld && !wasHeld)
        hold();
    else if (wasHeld && !isHeld)
        letGo();
    const double seconds = reverb.length.now / 1000.0;
    const double scale = scaleFor(reverb.length.now);
    const Times times = timesFor(roundTimes, scale, 0, sampleRate);
    // The first sound takes the shortest way in and the shortest round. Both are part of the gap, and with a shorter
    // gap than that the sound comes as soon as it can.
    const double firstWay = scale * std::ranges::min(entranceTimes) / 1000 + std::ranges::min(times) / sampleRate;
    const Damping damping = dampingFor(times, reverb.highCut.now, sampleRate * seconds, sampleRate);
    // It goes by both of them. A slide of one must not hurry a person who moves the other.
    const auto isAtMostASlide = [](HeardValue from, HeardValue to) { return to.slides || to.now == from.now; };
    const bool dampingSlides = isHeld == wasHeld && isAtMostASlide(before.length, reverb.length)
        && isAtMostASlide(before.highCut, reverb.highCut);
    if (!isHeld) { // Any other time or damping would take something away from what is held.
        rounds.moveTo(times);
        entrance.moveTo(timesFor(entranceTimes, scale, std::max(shortestGap, gap - firstWay), sampleRate));
        fresh.follow(damping.shareOfNew, dampingSlides, fadeFrames);
        held.follow(damping.shareOfOld, dampingSlides, fadeFrames);
        octave.ringFor(sampleRate * seconds, reverb.highCut.now, dampingSlides, fadeFrames);
    }
    loudness.follow({static_cast<float>(std::sqrt(1 - damping.energyKept)), dampingSlides}, fadeFrames);
    lowShare.follow({shareFor(reverb.lowCut.now, sampleRate), reverb.lowCut.slides}, fadeFrames);
    highShare.follow({shareFor(reverb.highCut.now, sampleRate), reverb.highCut.slides}, fadeFrames);
    volume.follow(shareOf(reverb.volume), fadeFrames);
    const double meanTime = std::reduce(times.begin(), times.end(), 0.0) / static_cast<double>(times.size());
    const double roundsInLength = sampleRate * seconds / meanTime;
    // An eighth of the sound can rise in each round. What is held keeps all of its tones.
    const double most = isHeld ? 0 : std::min(1.0, 8 * octavesInLength / roundsInLength);
    const bool shimmerSlides = isHeld == wasHeld && isAtMostASlide(before.length, reverb.length)
        && isAtMostASlide(before.shimmer, reverb.shimmer);
    octave.follow({static_cast<float>(most) * shareOf(reverb.shimmer).now, shimmerSlides}, fadeFrames);
}

/// From now on each round gives back all that went into it, and nothing new comes in. What is still in the Gap does.
void ReverbEffect::hold()
{
    gate.moveTo(0, gateFrames);
    sway.hold(fadeFrames);
    turns.begin();
    Sixteen everything;
    everything.fill(1);
    fresh.follow(everything, false, fadeFrames);
    held.follow({}, false, fadeFrames);
}

void ReverbEffect::letGo()
{
    gate.moveTo(1, gateFrames);
    sway.goOn(fadeFrames);
    turns.end();
}

void ReverbEffect::addTo(StereoBlock out, StereoBlock in, std::span<const float> played, float* loudest)
{
    const int frames = out.frames();
    const auto isQuiet = [&](int frame) {
        const auto at = static_cast<std::size_t>(frame);
        return std::abs(in.left[at]) < silence && std::abs(in.right[at]) < silence;
    };
    for (int done = 0; done < frames;) {
        if (isSilent() && (isClosed() || isQuiet(done))) {
            blockedFramesLeft = isQuiet(done) ? std::max(0, blockedFramesLeft - 1) : gateFrames;
            gate.next();
            if (!duck.isOff())
                duck.next(played, static_cast<std::size_t>(done));
            ++done;
            continue;
        }
        const int count = std::min(frames - done, framesAtOnce());
        const auto playedNow = played.empty() ? played : played.subspan(static_cast<std::size_t>(done));
        render(out.part(done, count), in.part(done, count), playedNow, loudest);
        done += count;
    }
}

/// Not beyond the frame where everything has ended, so that the size of the blocks makes no difference. A shorter Gap
/// or Length can have put that frame into the past.
int ReverbEffect::framesAtOnce()
{
    const int most = std::min(entrance.prepare(), rounds.prepare());
    framesToTheEnd = entrance.reach() + rounds.reach() + Sway::mostFrames(sampleRate) + octave.reach();
    return std::clamp(framesToTheEnd - quietFrames, 1, most);
}

void ReverbEffect::clear()
{
    forgetSound();
    blockedFramesLeft = 0;
    duck = Duck(sampleRate);
}

void ReverbEffect::forgetSound()
{
    entrance.forget();
    rounds.forget();
    sway.restart();
    turns.restart();
    octave.forget();
    cuts = {};
    dampened = {};
    quietFrames = 0;
    arrive();
}

void ReverbEffect::arrive()
{
    entrance.arrive();
    rounds.arrive();
    sway.arrive();
    fresh.arrive();
    held.arrive();
    octave.arrive();
    loudness.arrive();
    lowShare.arrive();
    highShare.arrive();
    volume.arrive();
}

float ReverbEffect::Cut::next(float sound, float lowPart, float highPart)
{
    low += lowPart * (sound - low);
    high += highPart * (sound - low - high);
    if (std::abs(low) < nearlyNothing)
        low = 0;
    if (std::abs(high) < nearlyNothing)
        high = 0;
    return high;
}

void ReverbEffect::render(StereoBlock out, StereoBlock in, std::span<const float> played, float* loudest)
{
    const auto frames = out.left.size();
    ReadLines::Block comingIn;
    ReadLines::Block heard;
    entrance.read(comingIn, out.frames());
    Sway::Block more;
    sway.next(more, out.frames());
    rounds.read(heard, out.frames(), &more);

    ReadLines::Block newest;
    for (std::size_t frame = 0; frame < frames; ++frame) {
        const float low = lowShare.next();
        const float high = highShare.next();
        const float loud = loudness.next() * gate.next();
        newest[frame][0] = loud * cuts[0].next(in.left[frame], low, high);
        newest[frame][1] = loud * cuts[1].next(in.right[frame], low, high);
    }
    entrance.write(newest, out.frames());

    float most = 0;
    for (std::size_t frame = 0; frame < frames; ++frame) {
        // Adds up the even ones and the odd ones.
        Sixteen sum = heard[frame];
        for (std::size_t half = 8; half >= 2; half /= 2)
            for (std::size_t n = 0; n < half; ++n)
                sum[n] += sum[n + half];
        const float now = shareOfEight * volume.next() * (duck.isOff() ? 1.0f : duck.next(played, frame));
        out.left[frame] += now * sum[0];
        out.right[frame] += now * sum[1];
        if (loudest != nullptr)
            most = std::max({most, std::abs(now * sum[0]), std::abs(now * sum[1])});
    }
    if (loudest != nullptr)
        *loudest = std::max(*loudest, most);

    ReadLines::Block& again = heard;
    const bool isTurning = !turns.isOff();
    for (std::size_t frame = 0; frame < frames; ++frame) {
        goRound(again[frame], comingIn[frame]);
        if (isTurning)
            turns.turn(again[frame]);
        int loudOnes = (std::abs(newest[frame][0]) >= silence) + (std::abs(newest[frame][1]) >= silence);
        for (const float value : again[frame])
            loudOnes += std::abs(value) >= silence;
        quietFrames = loudOnes > 0 ? 0 : quietFrames + 1;
    }
    rounds.write(again, out.frames());
    if (quietFrames >= framesToTheEnd)
        forgetSound();
}

/// Turns what is heard into what goes round once more, with what has just come in.
void ReverbEffect::goRound(Sixteen& sounds, const Sixteen& comingIn)
{
    const Sixteen& shareOfNew = fresh.next();
    const Sixteen& shareOfOld = held.next();
    for (std::size_t n = 0; n < sounds.size(); ++n) {
        const float value = shareOfNew[n] * sounds[n] + shareOfOld[n] * dampened[n];
        dampened[n] = std::abs(value) < nearlyNothing ? 0.0f : value;
    }
    for (std::size_t n = 0; n < sounds.size(); ++n)
        sounds[n] = dampened[n] + signs[n] * comingIn[n];
    if (!octave.isOff())
        octave.addTo(sounds, dampened);
    mix(sounds);
}

double decibelsLostPerSecond(const Reverb& reverb, double hertz, double sampleRate)
{
    const int milliseconds = reverb.length.value();
    const Times times = timesFor(roundTimes, scaleFor(milliseconds), 0, sampleRate);
    const Damping damping =
        dampingFor(times, reverb.highCut.value(), sampleRate * milliseconds / 1000, sampleRate);
    const double turn = std::cos(2 * std::numbers::pi * hertz / sampleRate);
    double lost = 0;
    double frames = 0;
    for (std::size_t n = 0; n < times.size(); ++n) {
        const double now = damping.shareOfNew[n];
        const double old = damping.shareOfOld[n];
        lost -= 10 * std::log10(now * now / (1 - 2 * old * turn + old * old));
        frames += times[n];
    }
    return lost / frames * sampleRate;
}

} // namespace iconsequence
