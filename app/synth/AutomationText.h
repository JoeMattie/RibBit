#pragma once

#include "app.h"
#include "core/model/Automation.h"
#include "core/model/Song.h"

#include <optional>
#include <vector>

namespace iconsequence {

// One change of an automation note in words.
struct ChangeText {
    juce::String control;            // Such as "Instrument 6, LFO speed" or "Instrument 6, oscillator 2, Pan"
    juce::String value;              // Such as "400 Hz"
    std::optional<ControlName> name; // Empty for what a newer version has put there.
    juce::String remark{};           // Why it may do nothing, such as "no Filter in FX 3 now". Mostly empty.

    friend bool operator==(const ChangeText&, const ChangeText&) = default;
};

// In the order that the controls have on screen: the instruments, each from left to right as on the Synth panel, then
// the tracks, the effects and the Master. What this version of the app does not know comes last. The song has the names
// of drawn waves, and the effects that stand in the rack now.
std::vector<ChangeText> textOf(const ControlChanges&, const Song&);

// For a place where the value does not follow: "FX 3 Filter, On", because "FX 3 Filter" alone would be the whole
// effect.
juce::String nameWithoutValue(const ChangeText&);

// Such as "FX 3 Filter, Cutoff: 800 Hz (no Filter in FX 3 now)"
juce::String inOneLine(const ChangeText&);

// A word that fits into a slot of the grid: the control such as "Cutoff", or how many there are. Empty for none.
juce::String shortTextOf(const ControlChanges&);

} // namespace iconsequence
