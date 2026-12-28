#pragma once

#include "../../app.h"

namespace iconsequence::mixer {

// Three schools of fish, a manta and bubbles in the window of the reverb, `seconds` after they set out. They lie in
// page units from the corner of the pedal, and are seen only inside `water`.
void drawOceanLife(juce::Graphics&, const juce::Path& water, double seconds);

} // namespace iconsequence::mixer
