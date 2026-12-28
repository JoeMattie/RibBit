#include "synth/voices/Envelope.h"

#include <algorithm>
#include <cmath>

namespace iconsequence {

namespace {

constexpr double cutMs = 5;
constexpr double silence = 0.00001; // 100 dB down.

/// Multiplying by this once a sample goes 60 dB down in the given number of samples.
double factorFor(double frames)
{
    constexpr double sixtyDecibelsDown = 0.001;
    return std::exp(std::log(sixtyDecibelsDown) / frames);
}

} // namespace

int Envelope::longestCut(double sampleRate)
{
    return static_cast<int>(std::ceil(cutMs * sampleRate / 1000)) + 1;
}

void Envelope::start(const PlayedControls& controls)
{
    released = cut = finished = false;
    rise = 0;
    fall = fade = cutLeft = 1;
    current = 0;
    sustain.jumpTo(controls[Control::sustain] / 100);
}

void Envelope::beginTick(const PlayedControls& controls, int frames)
{
    riseStep = 1 / (controls[Control::attack] * framesPerMs);
    const auto factorOf = [this](double ms) { return factorFor(ms * framesPerMs); };
    fallFactor = lastFall.of(controls[Control::decay], factorOf);
    fadeFactor = lastFade.of(controls[Control::release], factorOf);
    sustain.moveTo(controls[Control::sustain] / 100, frames);
}

float Envelope::next()
{
    const bool rising = !released && !cut && rise < 1; // A cut freezes the attack, so the level only falls.
    if (released)
        fade *= fadeFactor;
    else if (rising)
        rise = std::min(1.0, rise + riseStep);
    else
        fall *= fallFactor;
    if (cut)
        cutLeft = std::max(0.0, cutLeft - 1 / (cutMs * framesPerMs));

    const double held = sustain.next();
    const double level = rise * (held + (1 - held) * fall) * fade * cutLeft;
    finished = cutLeft == 0 || (!rising && level < silence);
    current = finished ? 0.0f : static_cast<float>(level);
    return current;
}

std::size_t Envelope::fill(std::span<float> levels)
{
    Envelope running = *this; // As in Filter::process().
    std::size_t count = 0;
    while (count < levels.size() && !running.finished)
        levels[count++] = running.next();
    *this = running;
    return count;
}

} // namespace iconsequence
