#include "synth/voices/NoteLoudness.h"

#include "synth/voices/HeldTime.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace iconsequence {

namespace {

constexpr double silence = 0.00001; // 100 dB down, where a voice ends.

double lengthOf(const OscillatorSound& sound, double msPerStep)
{
    constexpr double framesPerMs = 1e6; // So many that rounding to whole ones does not matter.
    HeldTime held;
    held.prepare(1000 * framesPerMs);
    held.start(0);
    held.setStepLength(msPerStep * framesPerMs);
    const std::int64_t frames = held.framesLeft(sound);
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
}

void NoteLoudness::glideAt(double ms)
{
    for (Part& part : std::span(allParts).first(partCount))
        if (part.isHeldAt(ms))
            part.letGo = ms + part.length;
}

void NoteLoudness::letGoAt(double ms)
{
    for (Part& part : std::span(allParts).first(partCount))
        part.letGo = std::min(part.letGo, ms);
}

float NoteLoudness::at(double ms) const
{
    return loudest([=](const Part& part) { return part.levelAt(ms, 1); });
}

float NoteLoudness::heightAt(double ms) const
{
    return loudest([=](const Part& part) { return part.levelAt(ms, 0.5); });
}

double NoteLoudness::letGoTime() const
{
    return std::ranges::max(parts(), {}, &Part::letGo).letGo;
}

bool NoteLoudness::isHeldAt(double ms) const
{
    return std::ranges::any_of(parts(), [=](const Part& part) { return part.isHeldAt(ms); });
}

bool NoteLoudness::isDyingAwayAt(double ms) const
{
    return std::ranges::all_of(parts(), [=](const Part& part) { return part.isDyingAwayAt(ms); });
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
