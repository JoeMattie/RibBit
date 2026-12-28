#pragma once

#include "ToText.h"
#include "synth/instruments/ControlTable.h"

#include <optional>

namespace iconsequence {

// A control's value the way a musician writes it, such as "300 ms", "1.5 kHz", "-6 dB" or "Major".
juce::String valueText(const ControlInfo&, double value);

// The same with what a choice is also called, such as "4 steps (1/4)", for a menu, which has the room.
juce::String longValueText(const ControlInfo&, double value);

// Whether it says a number of percents. Pan does, with an L or R in place of the sign.
bool isShownInPercent(const ControlInfo&);

// What somebody meant by typing this, moved into the control's range, or nothing when there is no number
// in it. A number without a unit gets the unit that `valueNow` is shown in, so that "2" over "1.5 s" is two
// seconds. When that is out of range it gets the smaller unit, so that "200" is still 200 ms. Over Off, which
// shows no unit, a number without a unit gets the control's own unit, such as milliseconds.
std::optional<double> valueFromText(const ControlInfo&, const juce::String& typed, double valueNow);

} // namespace iconsequence
