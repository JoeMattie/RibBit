#pragma once

#include "core/model/Identity.h"
#include "core/model/Values.h"
#include "core/support/MapCount.h"

#include <map>
#include <optional>
#include <string>
#include <tuple>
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
    /// Belongs to the number in the song and not to the sound, so a file with only a sound does not have it.
    /// Without one, the number has its default colour.
    std::optional<OwnColour> colour{};

    /// Tells whether this is still the same sound. It stays when a setting or the name changes. Whoever
    /// puts another sound in its place gives that one an Identity() of its own.
    Identity sound{};
    MapCount mapCount{};

    /// Compares what is saved, so not the identity.
    friend bool operator==(const Instrument& one, const Instrument& other)
    {
        return std::tie(one.name, one.isDrum, one.synthVersion, one.controls, one.colour)
            == std::tie(other.name, other.isDrum, other.synthVersion, other.controls, other.colour);
    }
};

} // namespace iconsequence
