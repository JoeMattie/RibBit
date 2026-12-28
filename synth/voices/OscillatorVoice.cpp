#include "synth/voices/OscillatorVoice.h"

#include <cmath>

namespace iconsequence {

namespace {
constexpr double secondsToHear = 0.02; // As long as the mute of a track takes.
} // namespace

void OscillatorVoice::prepare(double newSampleRate)
{
    framesToHear = static_cast<int>(secondsToHear * newSampleRate);
    now.prepare(newSampleRate);
    tone.prepare(newSampleRate);
    filter.prepare(newSampleRate);
    envelope.prepare(newSampleRate);
    held.prepare(newSampleRate);
}

void OscillatorVoice::start(const Note& note, const OscillatorSound& sound, std::uint64_t seed, double stepsLate)
{
    settings = sound;
    tablesOfBefore = {};
    active = true;
    leftSong = false;
    fader = 1;
    heard.jumpTo(1);
    framesLeftInTick = 0;
    output = 0;
    held.start(stepsLate);

    now.start(note, *settings, RandomStream(2 * seed + 1));
    tone.start(now, RandomStream(2 * seed));
    filter.start(now.filterShares(), now.cutoff(), now.playedControls()[Control::resonance] / 100);
    envelope.start(now.playedControls());
    const auto [left, right] = now.sideGains();
    leftGain.jumpTo(left);
    rightGain.jumpTo(right);
}

void OscillatorVoice::glideTo(const Note& note, double stepsLate)
{
    endTick();
    now.glideTo(note);
    held.start(stepsLate);
}

void OscillatorVoice::changeChord(const ArpPitches& pitches)
{
    endTick();
    now.changeChord(pitches);
}

void OscillatorVoice::release()
{
    if (active && !envelope.hasBegun())
        end();
    envelope.release();
}

void OscillatorVoice::cutOff()
{
    if (active && !envelope.hasBegun())
        end();
    envelope.cutOff();
}

void OscillatorVoice::follow(const OscillatorSound* inSlot, double framesPerStep)
{
    if (!active || leftSong)
        return;
    const bool settingsChange = inSlot && inSlot->identity() == settings->identity() && *inSlot != *settings;
    if (settingsChange || stepLength != framesPerStep)
        endTick();
    if (settingsChange) {
        holdSoundingTables();
        settings = *inSlot;
    }
    stepLength = framesPerStep;
    held.setStepLength(framesPerStep);
}

void OscillatorVoice::setHeard(bool isHeard)
{
    const float wanted = isHeard ? 1.0f : 0.0f;
    if (envelope.hasBegun())
        heard.moveTo(wanted, framesToHear);
    else
        heard.jumpTo(wanted);
}

void OscillatorVoice::leaveSong(float faderOfTrack)
{
    if (!leftSong)
        fader = faderOfTrack;
    leftSong = true;
}

void OscillatorVoice::addTo(StereoBlock out)
{
    const std::int64_t timeIsOver = isHeld() ? held.framesLeft(*settings) : HeldTime::forever;
    held.moveOn(out.frames());
    for (int frame = 0; frame < out.frames() && active; ++frame) {
        if (frame == timeIsOver)
            release();
        if (framesLeftInTick == 0)
            beginTick();
        --framesLeftInTick;

        const double sample = filter.next(static_cast<double>(tone.next())) * static_cast<double>(envelope.next());
        const float gain = fader * heard.next();
        const float left = gain * static_cast<float>(sample * leftGain.next());
        const float right = gain * static_cast<float>(sample * rightGain.next());
        out.left[frame] += left;
        out.right[frame] += right;
        output = std::abs(left) + std::abs(right);
        active = !envelope.isFinished();
    }
    if (!active)
        end();
}

void OscillatorVoice::end()
{
    active = false;
    settings.reset();
    tablesOfBefore = {};
}

void OscillatorVoice::holdSoundingTables()
{
    const auto holdOn = [&](const WaveTable* table) {
        for (const auto& own : {settings->heldTable(), tablesOfBefore[0], tablesOfBefore[1]})
            if (own.get() == table)
                return own;
        return std::shared_ptr<const WaveTable>(); // One that lasts as long as the program.
    };
    tablesOfBefore = {holdOn(now.source().table), holdOn(now.sourceBefore().table)};
}

void OscillatorVoice::endTick()
{
    if (framesLeftInTick == 0)
        return;
    // Everything goes back to the start of the tick, and moves on only by what has been heard since.
    now = atTickStart;
    now.moveOn(framesInTick - framesLeftInTick);
    framesLeftInTick = 0;
}

void OscillatorVoice::beginTick()
{
    now.aimAt(*settings, stepLength);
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
