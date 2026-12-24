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

void Voice::start(const Note& note, const InstrumentSound& sound, double newFramesPerStep)
{
    playing = note.instrument;
    framesPerStep = newFramesPerStep;
    active = true;
    framesLeftInTick = 0;
    wave = &sound.wave();
    dip = 1;

    controls.jumpTo(sound);
    glide.jumpTo(note);
    envelope.start(controls);
    oscillator.start(*wave, loopsPerSample());
    const auto [left, right] = gains();
    leftGain.jumpTo(left);
    rightGain.jumpTo(right);
}

void Voice::glideTo(const Note& note, double newFramesPerStep)
{
    framesPerStep = newFramesPerStep;
    glide.slideTo(note);
}

void Voice::addTo(StereoBlock out, const InstrumentSound& sound)
{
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

void Voice::beginTick(const InstrumentSound& sound)
{
    framesLeftInTick = tickFrames;
    controls.follow(sound);
    glide.advance(tickFrames / (controls[Control::glideTime] * framesPerStep));
    followWave(sound.wave());

    envelope.beginTick(controls);
    oscillator.beginTick(*wave, loopsPerSample());
    const auto [left, right] = gains();
    leftGain.moveTo(left);
    rightGain.moveTo(right);
}

void Voice::followWave(const WaveTable& wanted)
{
    constexpr double dipSeconds = 0.005;
    const double step = tickFrames / (dipSeconds * sampleRate);
    if (wave == &wanted)
        dip = std::min(1.0, dip + step);
    else if (dip > 0)
        dip = std::max(0.0, dip - step);
    else
        wave = &wanted;
}

Voice::Gains Voice::gains() const
{
    using std::numbers::pi;
    const double loudness = glide.loudness() * controls[Control::volume] * dip;
    // Equal power, so a sound is as loud at the sides as in the middle. In the middle both gains are 1.
    const double angle = (controls[Control::pan] / 100 + 1) * pi / 4;
    const double atSides = std::numbers::sqrt2 * loudness;
    return {atSides * std::cos(angle), atSides * std::cos(pi / 2 - angle)};
}

} // namespace iconsequence
