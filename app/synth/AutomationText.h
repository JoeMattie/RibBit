#pragma once

#include "app.h"
#include "core/model/Automation.h"

#include <optional>
#include <vector>

namespace iconsequence {

// One change of an automation note in words.
struct ChangeText {
    juce::String control;            // Such as "Instrument 6, LFO speed" or "Instrument 6, oscillator 2, Pan"
    juce::String value;              // Such as "400 Hz"
    std::optional<ControlName> name; // Empty for what a newer version has put there.
};

// In the order that the controls have on screen: the instruments, the tracks, the Master. What this version of the app
// does not know comes last.
std::vector<ChangeText> textOf(const ControlChanges&);

// A word that fits into a slot of the grid: the control such as "Cutoff", or how many there are. Empty for none.
juce::String shortTextOf(const ControlChanges&);

} // namespace iconsequence
