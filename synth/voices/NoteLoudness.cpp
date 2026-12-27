#include "synth/voices/NoteLoudness.h"

#include "synth/voices/HeldTime.h"

namespace iconsequence {

namespace {

std::int64_t lengthOf(const InstrumentSound& sound, double sampleRate, double framesPerStep)
{
    HeldTime held;
    held.prepare(sampleRate);
    held.start(0);
    held.setStepLength(framesPerStep);
    return held.framesLeft(sound);
}

} // namespace

NoteLoudness::NoteLoudness(const InstrumentSound& sound, double sampleRate, double framesPerStep)
    : length(lengthOf(sound, sampleRate, framesPerStep)), framesLeft(length)
{
    constexpr int parts = 1000; // Of a sample.
    isRoundedUp = lengthOf(sound, parts * sampleRate, parts * framesPerStep) / parts < length;

    PlayedControls controls;
    controls.jumpTo(sound);
    envelope.prepare(sampleRate);
    envelope.start(controls);
    envelope.beginTick(controls, 1); // Nobody turns a knob, so one tick is enough for the whole note.
}

float NoteLoudness::next()
{
    if (framesLeft-- == 0)
        release();
    return envelope.next();
}

} // namespace iconsequence
