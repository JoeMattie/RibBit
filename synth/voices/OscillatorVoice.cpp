#include "synth/voices/OscillatorVoice.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>
#include <utility>

namespace iconsequence {

void OscillatorVoice::prepare(double newSampleRate)
{
    now.prepare(newSampleRate);
    tone.prepare(newSampleRate);
    filter.prepare(newSampleRate);
    envelope.prepare(newSampleRate);
    held.prepare(newSampleRate);
}

void OscillatorVoice::start(const Note& note, const OscillatorSound& sound, std::uint64_t seed, double stepsLate)
{
    settings = sound;
    isAimed = false;
    tablesOfBefore = {};
    active = true;
    leftSong = false;
    fader = 1;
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
    for (int frame = 0; frame < out.frames() && active;) {
        if (frame == timeIsOver)
            release();
        if (!active)
            break;
        if (framesLeftInTick == 0)
            beginTick();
        int frames = std::min(framesLeftInTick, out.frames() - frame);
        if (timeIsOver > frame)
            frames = static_cast<int>(std::min<std::int64_t>(frames, timeIsOver - frame));
        addPart(out.part(frame, frames));
        framesLeftInTick -= frames;
        frame += frames;
    }
    if (!active)
        end();
}

void OscillatorVoice::addPart(StereoBlock out)
{
    const auto frames = static_cast<std::size_t>(out.frames());
    std::array<float, longestTick> tones, levels;
    std::array<double, longestTick> samples;
    tone.fill(tones, frames);
    std::ranges::copy(std::span(tones).first(frames), samples.begin());
    filter.process(std::span(samples).first(frames));
    const std::size_t heard = envelope.fill(std::span(levels).first(frames));

    Ramp leftNow = leftGain, rightNow = rightGain;
    const float faderNow = fader;
    float size = output;
    for (std::size_t frame = 0; frame < heard; ++frame) {
        const double sample = samples[frame] * static_cast<double>(levels[frame]);
        const float left = faderNow * static_cast<float>(sample * leftNow.next());
        const float right = faderNow * static_cast<float>(sample * rightNow.next());
        out.left[frame] += left;
        out.right[frame] += right;
        size = std::abs(left) + std::abs(right);
    }
    output = size;
    leftGain = leftNow;
    rightGain = rightNow;
    active = !envelope.isFinished();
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
    isAimed = false;
    if (framesLeftInTick == 0)
        return;
    // Everything goes back to the start of the tick, and moves on only by what has been heard since.
    now = atTickStart;
    now.moveOn(framesInTick - framesLeftInTick);
    framesLeftInTick = 0;
}

void OscillatorVoice::beginTick()
{
    if (!std::exchange(isAimed, true))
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
