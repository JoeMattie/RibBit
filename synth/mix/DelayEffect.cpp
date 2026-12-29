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
constexpr float silence = 0.00001f;      // 100 dB down, where a voice ends, too.
constexpr float nearlyNothing = 1e-15f;  // Even smaller numbers would take some computers much longer.

int longestTime(double sampleRate)
{
    const double longestStep = 2 * framesPerStep(Tempo{Tempo::lowest}, sampleRate); // At half speed.
    return static_cast<int>(std::ceil(EchoSteps::longest().of(longestStep)));
}

} // namespace

EchoLine::EchoLine(double sampleRate)
    : length(longestTime(sampleRate))
    , fadeFrames(static_cast<int>(fadeSeconds * sampleRate))
    , line(std::make_unique<float[]>(static_cast<std::size_t>(length)))
{
}

void EchoLine::follow(const Settings& settings)
{
    wantedTime = std::clamp(settings.frames, 1, length);
    repeats.follow(settings.repeats, fadeFrames);
    volume.follow(settings.volume, fadeFrames);
    brightness.follow(settings.brightness, fadeFrames);
    if (isSilent())
        arrive();
}

void EchoLine::addTo(std::span<float> out, std::span<const float> in, std::span<const float> gains)
{
    for (std::size_t frame = 0; frame < out.size(); ++frame) {
        if (staysSilent(in[frame]))
            continue;
        const float before = echo();
        take(in[frame], before);
        const float share = nextVolume();
        out[frame] += (gains.empty() ? share : gains[frame] * share) * before; // Rounds as without `gains`.
    }
}

void EchoLine::clear()
{
    framesKept = 0;
    quietFrames = 0;
    dampened = 0;
    arrive();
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

float EchoLine::echo()
{
    if (fadeLeft == 0 && time != wantedTime) {
        timeBefore = time;
        time = wantedTime;
        fadeLeft = fadeFrames;
    }
    float due = soundBefore(time);
    reach = time;
    if (fadeLeft > 0) {
        const float shareOfBefore = static_cast<float>(fadeLeft--) / static_cast<float>(fadeFrames);
        due += shareOfBefore * (soundBefore(timeBefore) - due);
        reach = std::max(time, timeBefore);
    }
    return due;
}

void EchoLine::take(float sound, float before)
{
    if (staysSilent(sound + repeats.now() * before))
        return;
    dampened += brightness.next() * (sound + repeats.next() * before - dampened);
    if (std::abs(dampened) < nearlyNothing)
        dampened = 0;
    line[static_cast<std::size_t>(writeAt)] = dampened;
    writeAt = writeAt + 1 == length ? 0 : writeAt + 1;
    framesKept = std::min(framesKept + 1, length);

    quietFrames = std::abs(dampened) < silence ? quietFrames + 1 : 0;
    if (quietFrames >= reach)
        clear();
}

/// The sample that was written this many samples ago.
float EchoLine::soundBefore(int frames) const
{
    if (frames > framesKept)
        return 0;
    const int at = writeAt - frames;
    return line[static_cast<std::size_t>(at < 0 ? at + length : at)];
}

DelayEffect::DelayEffect(double sampleRateToUse)
    : sampleRate(sampleRateToUse)
    , fadeFrames(static_cast<int>(fadeSeconds * sampleRateToUse))
    , left(sampleRateToUse)
    , right(sampleRateToUse)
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
    if (isSilent())
        crossing.arrive();
    duck.follow(delay.duck, isSilent());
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
    if (!crossing.isStill() || crossing.now() > 0) {
        addCrossing(out, in, gains);
        return;
    }
    left.addTo(out.left, in.left, gains);
    right.addTo(out.right, in.right, gains);
}

/// Both sides of the sound go in on the left, half of each, so that a sound in the middle is as loud as without
/// Ping-pong. What was on its way before goes on from where it is.
void DelayEffect::addCrossing(StereoBlock out, StereoBlock in, std::span<const float> gains)
{
    for (std::size_t frame = 0; frame < out.left.size(); ++frame) {
        const float over = crossing.next();
        const float stays = 1 - over;
        const float ofLeft = left.echo();
        const float ofRight = right.echo();
        const float both = (in.left[frame] + in.right[frame]) / 2;
        left.take(stays * in.left[frame] + over * both, stays * ofLeft + over * ofRight);
        right.take(stays * in.right[frame], stays * ofRight + over * ofLeft);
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
    duck = Duck(sampleRate);
}

} // namespace iconsequence
