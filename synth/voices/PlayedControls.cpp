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
    case Control::soundVolume:
        return true;
    default:
        return false;
    }
}

} // namespace

void PlayedControls::jumpTo(const OscillatorSound& sound)
{
    aimAt(sound);
    values = wanted;
}

void PlayedControls::aimAt(const OscillatorSound& sound)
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
    const double share = shareOfWay(frames, followSeconds, sampleRate);
    for (std::size_t index = 0; index < values.size(); ++index) {
        double& value = values[index];
        if (value == wanted[index])
            continue;
        if (controlInfo(static_cast<Control>(index)).scale == ControlScale::logarithmic)
            value = std::exp(moved(std::log(value), std::log(wanted[index]), share));
        else
            value = moved(value, wanted[index], share);
    }
}

} // namespace iconsequence
