#include "synth/mix/DelayEffect.h"

#include "core/playback/Timing.h"

#include <algorithm>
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
    return static_cast<int>(std::ceil(EchoSteps::highest * longestStep));
}

float shareOf(int percent)
{
    return static_cast<float>(percent) / 100;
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
    repeats.moveTo(settings.repeats, fadeFrames);
    volume.moveTo(settings.volume, fadeFrames);
    brightness.moveTo(settings.brightness, fadeFrames);
    if (isSilent())
        arrive();
}

void EchoLine::addTo(std::span<float> out, std::span<const float> in)
{
    for (std::size_t frame = 0; frame < out.size(); ++frame) {
        if (isSilent() && std::abs(brightness.now() * in[frame]) < silence)
            continue;
        const float echo = next(in[frame]);
        out[frame] += volume.next() * echo;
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

float EchoLine::next(float sound)
{
    if (fadeLeft == 0 && time != wantedTime) {
        timeBefore = time;
        time = wantedTime;
        fadeLeft = fadeFrames;
    }
    float echo = soundBefore(time);
    int reach = time;
    if (fadeLeft > 0) {
        const float shareOfBefore = static_cast<float>(fadeLeft--) / static_cast<float>(fadeFrames);
        echo += shareOfBefore * (soundBefore(timeBefore) - echo);
        reach = std::max(time, timeBefore);
    }

    dampened += brightness.next() * (sound + repeats.next() * echo - dampened);
    if (std::abs(dampened) < nearlyNothing)
        dampened = 0;
    line[static_cast<std::size_t>(writeAt)] = dampened;
    writeAt = writeAt + 1 == length ? 0 : writeAt + 1;
    framesKept = std::min(framesKept + 1, length);

    quietFrames = std::abs(dampened) < silence ? quietFrames + 1 : 0;
    if (quietFrames >= reach)
        clear();
    return echo;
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
    : sampleRate(sampleRateToUse), left(sampleRateToUse), right(sampleRateToUse)
{
}

void DelayEffect::follow(const Delay& delay, double stepFrames)
{
    const double turn = 2 * std::numbers::pi * delay.highCut.value() / sampleRate;
    const auto settingsOf = [&](EchoSteps steps) {
        return EchoLine::Settings{.frames = static_cast<int>(std::lround(steps.value() * stepFrames)),
            .repeats = shareOf(delay.repeats.value()),
            .brightness = static_cast<float>(1 - std::exp(-turn)),
            .volume = shareOf(delay.volume.value())};
    };
    left.follow(settingsOf(delay.left));
    right.follow(settingsOf(delay.right));
}

void DelayEffect::addTo(StereoBlock out, StereoBlock in)
{
    left.addTo(out.left, in.left);
    right.addTo(out.right, in.right);
}

void DelayEffect::clear()
{
    left.clear();
    right.clear();
}

} // namespace iconsequence
