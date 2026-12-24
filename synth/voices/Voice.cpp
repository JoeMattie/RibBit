#include "synth/voices/Voice.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace iconsequence {

void Voice::prepare(double newSampleRate)
{
    sampleRate = newSampleRate;
    controls.prepare(sampleRate);
    envelope.prepare(sampleRate);
}

void Voice::start(const Note& note, const InstrumentSound& sound)
{
    playing = note.instrument;
    active = true;
    framesLeftInTick = 0;
    wave = &sound.wave();
    dip = 1;

    controls.jumpTo(sound);
    glide.jumpTo(note);
    envelope.start(controls);
    oscillator.start(*wave, loopsPerSample());
    const auto [left, right] = sideGains();
    leftGain.jumpTo(left);
    rightGain.jumpTo(right);
}

void Voice::glideTo(const Note& note)
{
    endTick();
    glide.slideTo(note);
}

void Voice::addTo(StereoBlock out, const InstrumentSound* sound, double framesPerStep)
{
    if (stepLength != framesPerStep)
        endTick();
    stepLength = framesPerStep;

    for (int frame = 0; frame < out.frames() && active; ++frame) {
        if (framesLeftInTick == 0)
            beginTick(sound);
        --framesLeftInTick;

        const float sample = oscillator.next() * envelope.next();
        out.left[frame] += sample * static_cast<float>(leftGain.next());
        out.right[frame] += sample * static_cast<float>(rightGain.next());
        active = !envelope.isFinished();
    }
}

void Voice::endTick()
{
    glide.move(-framesLeftInTick * slidePerFrame); // Takes back the part that has not been heard.
    framesLeftInTick = 0;
}

void Voice::beginTick(const InstrumentSound* sound)
{
    slidePerFrame = 1 / (controls[Control::glideTime] * stepLength);
    const int frames = framesLeftInTick = framesInNextTick();
    if (sound) {
        controls.follow(*sound, frames);
        followWave(sound->wave(), frames);
    }
    glide.move(frames * slidePerFrame);

    envelope.beginTick(controls, frames);
    oscillator.beginTick(*wave, loopsPerSample(), frames);
    const auto [left, right] = sideGains();
    leftGain.moveTo(left, frames);
    rightGain.moveTo(right, frames);
}

int Voice::framesInNextTick() const
{
    if (glide.left() <= 0)
        return longestTick;
    // A glide that ends between two samples gets a tick of one sample there.
    constexpr double roundingError = 1e-6;
    const double wholeFramesLeft = std::floor(glide.left() / slidePerFrame + roundingError);
    return static_cast<int>(std::clamp(wholeFramesLeft, 1.0, static_cast<double>(longestTick)));
}

void Voice::followWave(const WaveTable& wanted, int frames)
{
    constexpr double dipSeconds = 0.005;
    const double step = frames / (dipSeconds * sampleRate);
    if (wave == &wanted)
        dip = std::min(1.0, dip + step);
    else if (dip > 0)
        dip = std::max(0.0, dip - step);
    else
        wave = &wanted;
}

double Voice::gain() const
{
    return glide.loudness() * controls[Control::volume] * dip;
}

Voice::Gains Voice::sideGains() const
{
    using std::numbers::pi;
    // Equal power, so a sound is as loud at the sides as in the middle. In the middle both gains are 1.
    const double angle = (controls[Control::pan] / 100 + 1) * pi / 4;
    const double atSides = std::numbers::sqrt2 * gain();
    return {atSides * std::cos(angle), atSides * std::cos(pi / 2 - angle)};
}

} // namespace iconsequence
