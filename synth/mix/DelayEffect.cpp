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
        if (isSilent() && std::abs(brightness.now() * in[frame]) < silence)
            continue;
        const float echo = next(in[frame]);
        const float share = volume.next();
        out[frame] += (gains.empty() ? share : gains[frame] * share) * echo; // Rounds as without `gains`.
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
    : sampleRate(sampleRateToUse), left(sampleRateToUse), right(sampleRateToUse), duck(sampleRateToUse)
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
        left.addTo(to.left, from.left, gains);
        right.addTo(to.right, from.right, gains);
    }
}

void DelayEffect::clear()
{
    left.clear();
    right.clear();
    duck = Duck(sampleRate);
}

} // namespace iconsequence
