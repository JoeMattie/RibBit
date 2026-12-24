#include "synth/voices/PlayedControls.h"

#include <cmath>

namespace iconsequence {

namespace {

bool wouldClick(Control control)
{
    return control == Control::sustain || control == Control::volume || control == Control::pan;
}

} // namespace

void PlayedControls::jumpTo(const InstrumentSound& sound)
{
    for (std::size_t index = 0; index < values.size(); ++index)
        values[index] = sound[static_cast<Control>(index)];
}

void PlayedControls::follow(const InstrumentSound& sound, int frames)
{
    constexpr double followSeconds = 0.005;
    const double share = 1 - std::exp(-frames / (followSeconds * sampleRate));
    for (std::size_t index = 0; index < values.size(); ++index) {
        const auto control = static_cast<Control>(index);
        values[index] += (wouldClick(control) ? share : 1) * (sound[control] - values[index]);
    }
}

} // namespace iconsequence
