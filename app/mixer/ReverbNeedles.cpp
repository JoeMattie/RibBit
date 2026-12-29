#include "ReverbNeedles.h"

namespace iconsequence::mixer {

ReverbNeedles::ReverbNeedles(juce::Range<float> dialToUse) : dial(dialToUse), needles(dialToUse) {}

bool ReverbNeedles::update(const LoudnessOfPlaces& workedOut, Clock::time_point now, double delaySeconds)
{
    heard.update(workedOut, now, delaySeconds);
    auto loudness = heard.decibels();
    for (auto& each : loudness)
        each = juce::Decibels::gainToDecibels(each, dial.getStart());
    return needles.follow(loudness, now);
}

void ReverbNeedles::clear()
{
    heard.clear();
    needles.rest();
}

} // namespace iconsequence::mixer
