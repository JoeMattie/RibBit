#include "synth/voices/Voice.h"

#include <cmath>

namespace iconsequence {

void Voice::prepare(double newSampleRate)
{
    now.prepare(newSampleRate);
    tone.prepare(newSampleRate);
    filter.prepare(newSampleRate);
    envelope.prepare(newSampleRate);
}

void Voice::start(const Note& note, const InstrumentSound& sound, std::uint64_t seed)
{
    playing = note.instrument;
    settings = sound;
    active = true;
    framesLeftInTick = 0;
    output = 0;

    now.start(note, settings, RandomStream(2 * seed + 1));
    tone.start(now, RandomStream(2 * seed));
    filter.start(now.filterShares(), now.cutoff(), now.playedControls()[Control::resonance] / 100);
    envelope.start(now.playedControls());
    const auto [left, right] = now.sideGains();
    leftGain.jumpTo(left);
    rightGain.jumpTo(right);
}

void Voice::glideTo(const Note& note)
{
    endTick();
    now.glideTo(note);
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

        const double sample = filter.next(static_cast<double>(tone.next())) * static_cast<double>(envelope.next());
        const auto left = static_cast<float>(sample * leftGain.next());
        const auto right = static_cast<float>(sample * rightGain.next());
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
