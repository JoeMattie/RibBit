#include "synth/voices/PlayedControls.h"

#include "synth/voices/Ramp.h"

#include <cmath>

namespace iconsequence {

void PlayedControls::prepare(double sampleRate)
{
    constexpr double followSeconds = 0.005;
    share = 1 - std::exp(-tickFrames / (followSeconds * sampleRate));
}

void PlayedControls::jumpTo(const InstrumentSound& sound)
{
    for (std::size_t index = 0; index < values.size(); ++index)
        values[index] = sound[static_cast<Control>(index)];
}

void PlayedControls::follow(const InstrumentSound& sound)
{
    for (std::size_t index = 0; index < values.size(); ++index)
        values[index] += share * (sound[static_cast<Control>(index)] - values[index]);
}

} // namespace iconsequence
