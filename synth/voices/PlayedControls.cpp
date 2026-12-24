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
    aimAt(sound);
    values = wanted;
}

void PlayedControls::aimAt(const InstrumentSound& sound)
{
    for (std::size_t index = 0; index < values.size(); ++index) {
        const auto control = static_cast<Control>(index);
        wanted[index] = sound[control];
        if (!wouldClick(control))
            values[index] = wanted[index];
    }
}

void PlayedControls::moveOn(int frames)
{
    constexpr double followSeconds = 0.005;
    const double share = 1 - std::exp(-frames / (followSeconds * sampleRate));
    for (std::size_t index = 0; index < values.size(); ++index)
        values[index] += share * (wanted[index] - values[index]);
}

} // namespace iconsequence
