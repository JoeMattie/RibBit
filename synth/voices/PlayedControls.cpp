#include "synth/voices/PlayedControls.h"

#include "synth/voices/Smooth.h"

#include <cmath>

namespace iconsequence {

namespace {

bool wouldClick(Control control)
{
    switch (control) {
    case Control::subLevel:
    case Control::cutoff:
    case Control::resonance:
    case Control::sweepToPitch:
    case Control::sweepToCutoff:
    case Control::sustain:
    case Control::volume:
    case Control::pan:
        return true;
    default:
        return false;
    }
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
    const double share = shareOfWay(frames, followSeconds, sampleRate);
    for (std::size_t index = 0; index < values.size(); ++index) {
        const auto control = static_cast<Control>(index);
        const double wanted = sound[control];
        double& value = values[index];
        if (value == wanted)
            continue;
        if (!wouldClick(control))
            value = wanted;
        else if (controlInfo(control).scale == ControlScale::logarithmic)
            value = std::exp(moved(std::log(value), std::log(wanted), share));
        else
            value = moved(value, wanted, share);
    }
}

} // namespace iconsequence
