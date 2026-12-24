#include "synth/voices/Voice.h"

#include <cmath>

namespace iconsequence {

void Voice::prepare(double newSampleRate)
{
    now.prepare(newSampleRate);
    tone.prepare(newSampleRate);
    filter.prepare(newSampleRate);
    envelope.prepare(newSampleRate);
    held.prepare(newSampleRate);
}

void Voice::start(const Note& note, const InstrumentSound& sound, std::uint64_t seed, double stepsLate)
{
    playing = note.instrument;
    settings = sound;
    active = true;
    leftSong = false;
    fader = 1;
    framesLeftInTick = 0;
    output = 0;
    held.start(stepsLate);

    now.start(note, settings, RandomStream(2 * seed + 1));
    tone.start(now, RandomStream(2 * seed));
    filter.start(now.filterShares(), now.cutoff(), now.playedControls()[Control::resonance] / 100);
    envelope.start(now.playedControls());
    const auto [left, right] = now.sideGains();
    leftGain.jumpTo(left);
    rightGain.jumpTo(right);
}

void Voice::glideTo(const Note& note, double stepsLate)
{
    endTick();
    now.glideTo(note);
    held.start(stepsLate);
}

void Voice::release()
{
    active = active && envelope.hasBegun();
    envelope.release();
}

void Voice::cutOff()
{
    active = active && envelope.hasBegun();
    envelope.cutOff();
}

void Voice::follow(const InstrumentSound* inSlot, double framesPerStep)
{
    if (leftSong)
        return;
    const bool settingsChange = inSlot && inSlot->identity() == settings.identity() && *inSlot != settings;
    if (settingsChange || stepLength != framesPerStep)
        endTick();
    if (settingsChange)
        settings = *inSlot;
    stepLength = framesPerStep;
    held.setStepLength(framesPerStep);
}

void Voice::leaveSong(float faderOfTrack)
{
    if (!leftSong)
        fader = faderOfTrack;
    leftSong = true;
}

void Voice::addTo(StereoBlock out)
{
    const std::int64_t timeIsOver = isHeld() ? held.framesLeft(settings) : HeldTime::forever;
    held.moveOn(out.frames());
    for (int frame = 0; frame < out.frames() && active; ++frame) {
        if (frame == timeIsOver)
            release();
        if (framesLeftInTick == 0)
            beginTick();
        --framesLeftInTick;

        const double sample = filter.next(static_cast<double>(tone.next())) * static_cast<double>(envelope.next());
        const float left = fader * static_cast<float>(sample * leftGain.next());
        const float right = fader * static_cast<float>(sample * rightGain.next());
        out.left[frame] += left;
        out.right[frame] += right;
        output = std::abs(left) + std::abs(right);
        active = !envelope.isFinished();
    }
}

void Voice::endTick()
{
    if (framesLeftInTick == 0)
        return;
    // Everything goes back to the start of the tick, and moves on only by what has been heard since.
    now = atTickStart;
    now.moveOn(framesInTick - framesLeftInTick);
    framesLeftInTick = 0;
}

void Voice::beginTick()
{
    now.aimAt(settings, stepLength);
    const int frames = framesInTick = framesLeftInTick = now.framesInNextTick();
    atTickStart = now;
    now.moveOn(frames);

    tone.beginTick(now, frames);
    filter.beginTick(now.filterShares(), now.cutoff(), now.playedControls()[Control::resonance] / 100, frames);
    envelope.beginTick(now.playedControls(), frames);
    const auto [left, right] = now.sideGains();
    leftGain.moveTo(left, frames);
    rightGain.moveTo(right, frames);
}

} // namespace iconsequence
