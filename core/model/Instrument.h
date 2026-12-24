#pragma once

#include "core/model/Values.h"

#include <map>
#include <string>
#include <variant>

namespace iconsequence {

inline constexpr int longestInstrumentName = 40; ///< In characters. See characterCount().

/// A setting of a kind that this version of the app does not have, such as a list. It keeps the text
/// that stood in the song file, so that saving writes it back unchanged.
struct UnknownValue {
    std::string json;

    friend bool operator==(const UnknownValue&, const UnknownValue&) = default;
};

/// The value of one setting: a number, or the id of a choice, such as "square".
using ControlValue = std::variant<double, std::string, UnknownValue>;

/// The settings of one instrument.
///
/// The song only stores values by id. What each id means, its range, its choices and its default are in
/// the control table in synth/instruments/ControlTable.h. A setting that is missing here has its default
/// value. One that the table does not know, or whose value it cannot use, is kept all the same, so a
/// newer song survives a load and save.
struct Instrument {
    std::string name;
    /// Marks a drum sound. It changes no sound by itself: transpose can leave drums alone, for example.
    bool isDrum = false;
    /// Kept as it is when it is newer than the synth. The synth then plays by its newest rules.
    SynthVersion synthVersion{1};
    std::map<std::string, ControlValue> controls;

    friend bool operator==(const Instrument&, const Instrument&) = default;
};

} // namespace iconsequence
