#include "synth/voices/Voice.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace iconsequence {

void Voice::prepare(double newSampleRate)
{
    sampleRate = newSampleRate;
    now.controls.prepare(sampleRate);
    envelope.prepare(sampleRate);
}

void Voice::start(const Note& note, const InstrumentSound& sound)
{
    playing = note.instrument;
    settings = sound;
    active = true;
    framesLeftInTick = 0;

    now.controls.jumpTo(settings);
    now.glide.jumpTo(note);
    now.wave = now.nextWave = &settings.wave();
    now.dip = 1;
    envelope.start(now.controls);
    oscillator.start(*now.wave, loopsPerSample());
    const auto [left, right] = sideGains();
    leftGain.jumpTo(left);
    rightGain.jumpTo(right);
}

void Voice::glideTo(const Note& note)
{
    endTick();
    now.glide.slideTo(note);
}

void Voice::addTo(StereoBlock out, const InstrumentSound* sound, double framesPerStep)
{
    // The settings do not say whether a knob was turned or another song was opened, and the end of a note
    // must not change to an instrument of the new song.
    const bool settingsChange = isHeld() && sound && *sound != settings;
    if (settingsChange || stepLength != framesPerStep)
        endTick();
    if (settingsChange)
        settings = *sound;
    stepLength = framesPerStep;

    for (int frame = 0; frame < out.frames() && active; ++frame) {
        if (framesLeftInTick == 0)
            beginTick();
        --framesLeftInTick;

        const float sample = oscillator.next() * envelope.next();
        out.left[frame] += sample * static_cast<float>(leftGain.next());
        out.right[frame] += sample * static_cast<float>(rightGain.next());
        active = !envelope.isFinished();
    }
}

void Voice::endTick()
{
    if (framesLeftInTick == 0)
        return;
    // Everything goes back to the start of the tick, and moves on only by what has been heard since.
    now = atTickStart;
    moveOn(framesInTick - framesLeftInTick);
    framesLeftInTick = 0;
}

void Voice::beginTick()
{
    // All settings come in here, before anything is worked out from them.
    now.controls.aimAt(settings);
    now.nextWave = &settings.wave();
    slidePerFrame = 1 / (now.controls[Control::glideTime] * stepLength);

    const int frames = framesInTick = framesLeftInTick = framesInNextTick();
    atTickStart = now;
    moveOn(frames);

    envelope.beginTick(now.controls, frames);
    oscillator.beginTick(*now.wave, loopsPerSample(), frames);
    const auto [left, right] = sideGains();
    leftGain.moveTo(left, frames);
    rightGain.moveTo(right, frames);
}

void Voice::moveOn(int frames)
{
    now.controls.moveOn(frames);
    now.glide.move(frames * slidePerFrame);
    moveDip(frames);
}

int Voice::framesInNextTick() const
{
    // What ends between two samples gets a tick of one sample there. The wave changes when the dip is over.
    double frames = longestTick;
    const auto endOnTime = [&frames](double left, double perFrame) {
        constexpr double roundingError = 1e-6;
        if (left > 0)
            frames = std::min(frames, std::floor(left / perFrame + roundingError));
    };
    endOnTime(now.glide.left(), slidePerFrame);
    endOnTime(isLeavingWave() ? now.dip : 1 - now.dip, dipPerFrame());
    return static_cast<int>(std::max(1.0, frames));
}

double Voice::dipPerFrame() const
{
    constexpr double dipSeconds = 0.005;
    return 1 / (dipSeconds * sampleRate);
}

void Voice::moveDip(int frames)
{
    if (now.dip == 0)
        now.wave = now.nextWave;
    now.dip += frames * (isLeavingWave() ? -dipPerFrame() : dipPerFrame());

    // A trace that is left by rounding would cost another sample.
    constexpr double roundingError = 1e-9;
    if (now.dip < roundingError)
        now.dip = 0;
    if (now.dip > 1 - roundingError)
        now.dip = 1;
}

double Voice::gain() const
{
    return now.glide.loudness() * now.controls[Control::volume] * now.dip;
}

Voice::Gains Voice::sideGains() const
{
    using std::numbers::pi;
    // Equal power, so a sound is as loud at the sides as in the middle. In the middle both gains are 1.
    const double angle = (now.controls[Control::pan] / 100 + 1) * pi / 4;
    const double atSides = std::numbers::sqrt2 * gain();
    return {atSides * std::cos(angle), atSides * std::cos(pi / 2 - angle)};
}

} // namespace iconsequence
