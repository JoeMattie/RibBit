#pragma once

#include "../controls/MeantSwitch.h"

namespace iconsequence::mixer {

// What a click on a button of the mixer changes: a control of the song or of an automation note, and from which state.
struct SwitchPlace {
    std::optional<Identity> song{};
    std::optional<ControlName> control{};
    std::optional<AutomationNoteAt> note{};
    bool isOn = false;

    bool operator==(const SwitchPlace&) const = default;
};

} // namespace iconsequence::mixer
