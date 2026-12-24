#include "synth/voices/Voice.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace iconsequence {

void Voice::prepare(double newSampleRate)
{
    sampleRate = newSampleRate;
    controls.prepare(sampleRate);
    lfo.prepare(sampleRate);
    tone.prepare(sampleRate);
    filter.prepare(sampleRate);
    envelope.prepare(sampleRate);
}

void Voice::start(const Note& note, const InstrumentSound& sound, std::uint64_t seed)
{
    playing = note.instrument;
    settings = sound;
    active = true;
    framesLeftInTick = 0;
    last = {};

    controls.jumpTo(settings);
    glide.jumpTo(note);
    sweep.start();
    lfo.start(settings, RandomStream(2 * seed + 1));
    tone.start(settings, pitch(), controls[Control::subLevel] / 100, RandomStream(2 * seed));
    filter.start(settings.choice<FilterType>(Control::filterType), cutoff(), controls[Control::resonance] / 100);
    envelope.start(controls);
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
    if (sound)
        settings = *sound;
    if (stepLength != framesPerStep)
        endTick();
    stepLength = framesPerStep;

    for (int frame = 0; frame < out.frames() && active; ++frame) {
        if (framesLeftInTick == 0)
            beginTick();
        --framesLeftInTick;

        const double sample = filter.next(static_cast<double>(tone.next())) * static_cast<double>(envelope.next());
        last = {static_cast<float>(sample * leftGain.next()), static_cast<float>(sample * rightGain.next())};
        out.left[frame] += last.left;
        out.right[frame] += last.right;
        active = !envelope.isFinished();
    }
}

void Voice::endTick()
{
    // Takes back what has not been heard of it.
    glide.takeBack(framesLeftInTick);
    sweep.move(-framesLeftInTick);
    lfo.takeBack(framesLeftInTick);
    tone.takeBack(framesLeftInTick);
    framesLeftInTick = 0;
}

void Voice::beginTick()
{
    glide.setSpeed(1 / (controls[Control::glideTime] * stepLength));
    sweep.setSpeed(1000 / (controls[Control::sweepTime] * sampleRate));
    lfo.setSpeed(settings, stepLength);
    tone.setSpeed(settings, stepLength);
    const int frames = std::min({glide.framesUntilEnd(), lfo.framesUntilJump(settings), tone.framesUntilJump()});
    framesLeftInTick = frames;

    controls.follow(settings, frames);
    glide.move(frames);
    sweep.move(frames);
    lfo.move(settings, frames);

    tone.beginTick(settings, pitch(), controls[Control::subLevel] / 100, frames);
    filter.beginTick(
        settings.choice<FilterType>(Control::filterType), cutoff(), controls[Control::resonance] / 100, frames);
    envelope.beginTick(controls, frames);
    const auto [left, right] = sideGains();
    leftGain.moveTo(left, frames);
    rightGain.moveTo(right, frames);
}

double Voice::sweepLevel() const
{
    return std::pow(0.001, sweep.now());
}

double Voice::pitch() const
{
    const double semitones =
        settings[Control::tune] + controls[Control::sweepToPitch] * sweepLevel() + lfo.semitones();
    return glide.hertz() * std::exp2(semitones / 12) / sampleRate;
}

double Voice::cutoff() const
{
    // Any higher, and the filter would not be stable at low sample rates.
    const double highest = std::min(controlInfo(Control::cutoff).highest, WaveTable::highestPitch * sampleRate);
    const double octaves = controls[Control::sweepToCutoff] * sweepLevel() + lfo.octaves();
    return std::clamp(controls[Control::cutoff] * std::exp2(octaves), controlInfo(Control::cutoff).lowest, highest);
}

double Voice::loudness() const
{
    return static_cast<double>(envelope.level()) * glide.loudness() * controls[Control::volume];
}

Voice::Gains Voice::sideGains() const
{
    using std::numbers::pi;
    // Equal power, so a sound is as loud at the sides as in the middle. In the middle both gains are 1.
    const double side = std::clamp(controls[Control::pan] / 100 + lfo.pan(), -1.0, 1.0);
    const double angle = (side + 1) * pi / 4;
    const double atSides = std::numbers::sqrt2 * glide.loudness() * controls[Control::volume] * lfo.loudness();
    return {atSides * std::cos(angle), atSides * std::cos(pi / 2 - angle)};
}

} // namespace iconsequence
