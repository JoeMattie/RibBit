#include "ReverbNeedles.h"

#include "pedals/OceanReverb.h"

namespace iconsequence::mixer {

ReverbNeedles::ReverbNeedles() : needles(oceanDial) {}

bool ReverbNeedles::update(const LoudnessOfPlaces& workedOut, Clock::time_point now, double delaySeconds)
{
    heard.update(workedOut, now, delaySeconds);
    auto loudness = heard.decibels();
    for (auto& each : loudness)
        each = juce::Decibels::gainToDecibels(each, oceanDial.getStart());
    return needles.follow(loudness, now);
}

void ReverbNeedles::clear()
{
    heard.clear();
    needles.rest();
}

} // namespace iconsequence::mixer
