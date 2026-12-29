#include "synth/mix/DelayEffect.h"

#include "core/playback/Timing.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace iconsequence {

namespace {

constexpr double fadeSeconds = 0.02;
constexpr double wearSeconds = 0.2; // The wobble moves the echoes, so in less time one would hear their pitch jump.
constexpr float silence = 0.00001f;      // 100 dB down, where a voice ends, too.
constexpr float nearlyNothing = 1e-15f;  // Even smaller numbers would take some computers much longer.

int longestTime(double sampleRate)
{
    const double longestStep = 2 * framesPerStep(Tempo{Tempo::lowest}, sampleRate); // At half speed.
    return static_cast<int>(std::ceil(EchoSteps::longest().of(longestStep)));
}

} // namespace

EchoLine::EchoLine(double sampleRate)
    : longest(longestTime(sampleRate))
    , mostLater(TapeWobble::mostFrames(sampleRate) + 2) // And the samples beside.
    , length(longest + mostLater)
    , fadeFrames(static_cast<int>(fadeSeconds * sampleRate))
    , line(std::make_unique<float[]>(static_cast<std::size_t>(length)))
{
}

void EchoLine::follow(const Settings& settings)
{
    wantedTime = std::clamp(settings.frames, 1, longest);
    repeats.follow(settings.repeats, fadeFrames);
    volume.follow(settings.volume, fadeFrames);
    brightness.follow(settings.brightness, fadeFrames);
}

void EchoLine::addTo(std::span<float> out, std::span<const float> in, std::span<const float> gains)
{
    for (std::size_t frame = 0; frame < out.size(); ++frame) {
        if (staysSilent(in[frame]))
            continue;
        const float before = echo();
        take(in[frame], before);
        if (isSilent())
            arrive();
        const float share = nextVolume();
        out[frame] += (gains.empty() ? share : gains[frame] * share) * before; // Rounds as without `gains`.
    }
}

void EchoLine::clear()
{
    forgetSound();
    arrive();
}

void EchoLine::forgetSound()
{
    framesKept = 0;
    quietFrames = 0;
    dampened = 0;
}

void EchoLine::arrive()
{
    time = wantedTime;
    fadeLeft = 0;
    repeats.arrive();
    volume.arrive();
    brightness.arrive();
}

bool EchoLine::staysSilent(float sound) const
{
    return isSilent() && std::abs(brightness.now() * sound) < silence;
}

float EchoLine::echo(float later)
{
    if (fadeLeft == 0 && time != wantedTime) {
        timeBefore = time;
        time = wantedTime;
        fadeLeft = fadeFrames;
    }
    const auto dueAfter = [&](int frames) {
        return later == 0 ? soundBefore(frames) : soundBetween(frames, later);
    };
    float due = dueAfter(time);
    reach = time;
    if (fadeLeft > 0) {
        const float shareOfBefore = static_cast<float>(fadeLeft--) / static_cast<float>(fadeFrames);
        due += shareOfBefore * (dueAfter(timeBefore) - due);
        reach = std::max(time, timeBefore);
    }
    return due;
}

void EchoLine::take(float sound, float before, float wear)
{
    float coming = sound + repeats.next() * before;
    if (staysSilent(coming))
        return;
    if (wear > 0) {
        coming = roundedByTape(coming, wear);
        reach += mostLater;
    }
    dampened += brightness.next() * (coming - dampened);
    if (std::abs(dampened) < nearlyNothing)
        dampened = 0;
    line[static_cast<std::size_t>(writeAt)] = dampened;
    writeAt = writeAt + 1 == length ? 0 : writeAt + 1;
    framesKept = std::min(framesKept + 1, length);

    quietFrames = std::abs(dampened) < silence ? quietFrames + 1 : 0;
    if (quietFrames >= reach)
        forgetSound();
}

/// The sample that was written this many samples ago.
float EchoLine::soundBefore(int frames) const
{
    if (frames > framesKept)
        return 0;
    const int at = writeAt - frames;
    return line[static_cast<std::size_t>(at < 0 ? at + length : at)];
}

/// The same between two samples, on a curve through the four around it.
float EchoLine::soundBetween(int frames, float later) const
{
    const float wholeLater = std::floor(later);
    const float part = later - wholeLater;
    const int whole = std::max(frames + static_cast<int>(wholeLater), 2); // The newest sample is one frame old.
    const float a = soundBefore(whole - 1);
    const float b = soundBefore(whole);
    const float c = soundBefore(whole + 1);
    const float d = soundBefore(whole + 2);
    return b + part / 2 * (c - a + part * (2 * a - 5 * b + 4 * c - d + part * (3 * (b - c) + d - a)));
}

DelayEffect::DelayEffect(double sampleRateToUse)
    : sampleRate(sampleRateToUse)
    , fadeFrames(static_cast<int>(fadeSeconds * sampleRateToUse))
    , wearFrames(static_cast<int>(wearSeconds * sampleRateToUse))
    , left(sampleRateToUse)
    , right(sampleRateToUse)
    , wobble(sampleRateToUse)
    , duck(sampleRateToUse)
{
}

void DelayEffect::follow(const HeardDelay& delay, double stepFrames)
{
    const double turn = 2 * std::numbers::pi * delay.highCut.now / sampleRate;
    const auto settingsOf = [&](EchoSteps time) {
        return EchoLine::Settings{.frames = static_cast<int>(std::lround(time.of(stepFrames))),
            .repeats = shareOf(delay.repeats),
            .brightness = {static_cast<float>(1 - std::exp(-turn)), delay.highCut.slides},
            .volume = shareOf(delay.volume)};
    };
    left.follow(settingsOf(delay.left));
    right.follow(settingsOf(delay.right));
    crossing.moveTo(delay.pingPong ? 1.0f : 0.0f, fadeFrames);
    wear.follow(shareOf(delay.tape), wearFrames);
    if (isSilent()) {
        crossing.arrive();
        wear.arrive();
        wobble.restart();
    }
    arriveWhereSilent();
    duck.follow(delay.duck, isSilent());
}

/// With Ping-pong, a silent side still gets the echoes of the other one, so a jump of Repeats would click there.
void DelayEffect::arriveWhereSilent()
{
    for (EchoLine* line : {&left, &right})
        if (areApart() ? line->isSilent() : isSilent())
            line->arrive();
}

void DelayEffect::addTo(StereoBlock out, StereoBlock in, std::span<const float> played)
{
    std::array<float, 64> room;
    const int most = duck.isOff() ? out.frames() : static_cast<int>(room.size());
    for (int done = 0; done < out.frames(); done += most) {
        const int count = std::min(most, out.frames() - done);
        const StereoBlock to = out.part(done, count);
        const StereoBlock from = in.part(done, count);
        std::span<float> gains;
        if (!duck.isOff()) {
            gains = std::span(room).first(to.left.size());
            for (std::size_t frame = 0; frame < gains.size(); ++frame)
                gains[frame] = duck.next(played, static_cast<std::size_t>(done) + frame);
        }
        addPart(to, from, gains);
    }
}

void DelayEffect::addPart(StereoBlock out, StereoBlock in, std::span<const float> gains)
{
    const bool isWorn = !wear.isStill() || wear.now() > 0;
    if (!areApart() || isWorn) {
        addTogether(out, in, gains);
        return;
    }
    left.addTo(out.left, in.left, gains);
    right.addTo(out.right, in.right, gains);
}

/// With Ping-pong, both sides of the sound go in on the left, half of each, so that a sound in the middle is as loud as
/// without it. What was on its way before goes on from where it is.
void DelayEffect::addTogether(StereoBlock out, StereoBlock in, std::span<const float> gains)
{
    for (std::size_t frame = 0; frame < out.left.size(); ++frame) {
        const float over = crossing.next();
        const float stays = 1 - over;
        const float worn = wear.next();
        if (worn == 0 || isSilent())
            wobble.restart(); // So that it does not matter what was before.
        const float later = worn > 0 ? worn * wobble.next() : 0.0f;
        const float ofLeft = left.echo(later);
        const float ofRight = right.echo(later);
        const float both = (in.left[frame] + in.right[frame]) / 2;
        left.take(stays * in.left[frame] + over * both, stays * ofLeft + over * ofRight, worn);
        right.take(stays * in.right[frame], stays * ofRight + over * ofLeft, worn);
        arriveWhereSilent();
        const float gain = gains.empty() ? 1.0f : gains[frame];
        out.left[frame] += gain * left.nextVolume() * ofLeft; // Rounds as in EchoLine::addTo().
        out.right[frame] += gain * right.nextVolume() * ofRight;
    }
}

void DelayEffect::clear()
{
    left.clear();
    right.clear();
    crossing.arrive();
    wear.arrive();
    wobble.restart();
    duck = Duck(sampleRate);
}

} // namespace iconsequence
