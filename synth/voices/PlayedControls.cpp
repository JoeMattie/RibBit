#include "synth/voices/PlayedControls.h"

#include <cmath>

namespace iconsequence {

void PlayedControls::jumpTo(const InstrumentSound& sound)
{
    for (std::size_t index = 0; index < values.size(); ++index)
        values[index] = sound[static_cast<Control>(index)];
}

void PlayedControls::follow(const InstrumentSound& sound, int frames)
{
    constexpr double followSeconds = 0.005;
    const double share = 1 - std::exp(-frames / (followSeconds * sampleRate));
    for (std::size_t index = 0; index < values.size(); ++index)
        values[index] += share * (sound[static_cast<Control>(index)] - values[index]);
}

} // namespace iconsequence
