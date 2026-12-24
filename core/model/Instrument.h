#pragma once

#include <map>
#include <string>

namespace iconsequence {

/// The settings of one instrument.
///
/// The song only stores values by name. What each name means, its range and its default are in the
/// control table in synth/instruments/ControlTable.h. A name that is missing here has its default
/// value. A name the table does not know is kept, so a newer song survives a load and save.
struct Instrument {
    std::string name;
    /// Marks a drum sound. It changes no sound by itself: transpose can leave drums alone, for example.
    bool isDrum = false;
    std::map<std::string, double> controls;

    friend bool operator==(const Instrument&, const Instrument&) = default;
};

} // namespace iconsequence
