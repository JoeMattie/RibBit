#pragma once

namespace iconsequence::mixer {

// One thing that a person can set about a delay, as whole numbers for a slider.
struct DelaySetting {
    const char* name;
    const char* explanation;
    int lowest, highest;
    int (*read)(const Delay&);
    void (*write)(Delay&, int);
    juce::String (*text)(int);
};

const std::array<DelaySetting, 5>& delaySettings();

juce::String nameOf(const Effect&); // Empty for an empty place.

} // namespace iconsequence::mixer
