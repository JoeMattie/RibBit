#include "synth/voices/NoteLoudness.h"

#include "synth/voices/Arpeggio.h"
#include "synth/voices/HeldTime.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <utility>

namespace iconsequence {

namespace {

constexpr double silence = 0.00001; // 100 dB down, where a voice ends.

double lengthOf(const OscillatorSound& sound, double msPerStep)
{
    constexpr double framesPerMs = 1e6; // So many that rounding to whole ones does not matter.
    HeldTime held;
    held.prepare(1000 * framesPerMs);
    held.start(0);
    held.setLength(sound);
    held.setStepLength(msPerStep * framesPerMs);
    const std::int64_t frames = held.framesLeft();
    return frames == HeldTime::forever ? std::numeric_limits<double>::infinity()
                                       : static_cast<double>(frames) / framesPerMs;
}

/// What is left of the loudness after a part of the time in which it goes 60 dB down.
double leftAfter(double part)
{
    static const double sixtyDecibelsDown = std::log(0.001); // This and std::exp() are quicker than std::pow().
    return part > 0 ? std::exp(part * sixtyDecibelsDown) : 1;
}

} // namespace

NoteLoudness::NoteLoudness(const InstrumentSound& sound, double msPerStep)
{
    for (std::size_t index = 0; index < mostOscillators; ++index)
        if (const OscillatorSound* oscillator = sound.oscillator(index)) {
            const double length = lengthOf(*oscillator, msPerStep);
            allParts[partCount++] = {.attack = (*oscillator)[Control::attack],
                                     .decay = (*oscillator)[Control::decay],
                                     .sustain = (*oscillator)[Control::sustain] / 100.0,
                                     .release = (*oscillator)[Control::release],
                                     .length = length,
                                     .letGo = length};
        }
    if (const double pitchesPerStep = sound.chosenAmount(Control::arpeggioSpeed); pitchesPerStep > 0)
        msPerPitch = msPerStep / pitchesPerStep;
}

NoteLoudness::NoteLoudness(const InstrumentSound& sound, const Note& note, double msPerStep)
    : NoteLoudness(sound, msPerStep)
{
    isRun = takesTurns(note, sound);
}

void NoteLoudness::glideAt(double ms)
{
    for (Part& part : parts())
        if (part.isHeldAt(ms - started))
            part.letGo = ms - started + part.length;
}

bool NoteLoudness::glideTo(const Note& next, const InstrumentSound& sound, double ms)
{
    const bool becomesRun = takesTurns(next, sound);
    if (isRun && becomesRun) { // The run keeps its beat, but the Length of the pitch that plays starts again.
        NoteLoudness pitch = *this;
        pitch.endRunAt(ms);
        pitch.glideAt(ms);
        allParts = pitch.allParts;
        turnOfLetGo = turnAt(ms);
        return true;
    }
    endRunAt(ms);
    if (!isHeldAt(ms))
        return false;
    glideAt(ms);
    isRun = becomesRun;
    runStarted = ms;
    turnOfLetGo = 0;
    return true;
}

void NoteLoudness::followLength(const InstrumentSound& sound, double msPerStep, double ms)
{
    if (isRun) // Each pitch of a run keeps the Length it began with.
        return;
    std::size_t partIndex = 0;
    for (std::size_t index = 0; index < mostOscillators; ++index) {
        const auto* oscillator = sound.oscillator(index);
        if (!oscillator)
            continue;
        Part& part = allParts[partIndex++];
        if (!part.isHeldAt(ms - started))
            continue;
        const double length = lengthOf(*oscillator, msPerStep);
        if (length == part.length)
            continue;
        part.length = length;
        // A glide restarts Length even when the new note has only one pitch.
        part.letGo = runStarted - started + part.length;
    }
}

void NoteLoudness::letGoAt(double ms)
{
    endRunAt(ms);
    for (Part& part : parts())
        part.letGo = std::min(part.letGo, ms - started);
}

double NoteLoudness::turnAt(double ms) const
{
    constexpr double roundingError = 1e-6;
    return std::floor((ms - runStarted + roundingError) / msPerPitch);
}

void NoteLoudness::endRunAt(double ms)
{
    if (!std::exchange(isRun, false))
        return;
    const double turn = turnAt(ms);
    if (turn < 1)
        return; // The first pitch is the sound that was there before the run.
    started = runStarted + turn * msPerPitch;
    if (turn != turnOfLetGo)
        for (Part& part : parts())
            part.letGo = part.length;
}

float NoteLoudness::at(double ms) const
{
    return loudestAt(ms, 1);
}

float NoteLoudness::heightAt(double ms) const
{
    return loudestAt(ms, 0.5);
}

double NoteLoudness::letGoTime() const
{
    return isRun ? std::numeric_limits<double>::infinity()
                 : started + std::ranges::max(parts(), {}, &Part::letGo).letGo;
}

bool NoteLoudness::isHeldAt(double ms) const
{
    return isRun || std::ranges::any_of(parts(), [=, this](const Part& part) { return part.isHeldAt(ms - started); });
}

bool NoteLoudness::isDyingAwayAt(double ms) const
{
    return !isRun
        && std::ranges::all_of(parts(), [=, this](const Part& part) { return part.isDyingAwayAt(ms - started); });
}

float NoteLoudness::loudestAt(double ms, double powerOfFalls) const
{
    if (!isRun)
        return loudest([=, this](const Part& part) { return part.levelAt(ms - started, powerOfFalls); });
    const bool isFirstPitch = turnAt(ms) < 1; // After a glide, it goes on with the sound that was there.
    return loudest([=, this](const Part& part) {
        const double top = isFirstPitch ? std::max(runStarted - started, std::min(part.attack, part.letGo))
                                        : std::min({part.attack, part.length, msPerPitch});
        return part.levelAt(std::min(ms - started, top), powerOfFalls);
    });
}

template <typename Level>
float NoteLoudness::loudest(Level levelOf) const
{
    float highest = 0;
    for (const Part& part : parts())
        highest = std::max(highest, levelOf(part));
    return highest;
}

float NoteLoudness::Part::levelAt(double ms, double powerOfFalls) const
{
    const double held = std::min(ms, letGo);
    const double rise = std::min(1.0, held / attack);
    const double fall = leftAfter(powerOfFalls * (held - attack) / decay);
    const double fade = leftAfter(powerOfFalls * (ms - letGo) / release);
    return static_cast<float>(rise * (sustain + (1 - sustain) * fall) * fade);
}

bool NoteLoudness::Part::isHeldAt(double ms) const
{
    constexpr double roundingError = 1e-6;
    const bool hasEnded = isDyingAwayAt(ms) && levelAt(ms, 1) < silence;
    return ms <= letGo + roundingError && !hasEnded;
}

bool NoteLoudness::Part::isDyingAwayAt(double ms) const
{
    return ms > letGo || (ms > attack && sustain < silence);
}

} // namespace iconsequence
