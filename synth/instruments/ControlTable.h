#pragma once

#include "core/model/Instrument.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace iconsequence {

/// Every setting an instrument has.
///
/// To add, change or remove a control, edit this list and the table in ControlTable.cpp, in the same
/// order, then use the control in a voice. The song file, undo and the sound engine go by the
/// table and need no change. The app can build its knobs from the table too.
enum class Control { waveform, volume, pan, glideTime, attack, release, count };

inline constexpr std::size_t controlCount = static_cast<std::size_t>(Control::count);

enum class ControlScale {
    linear,
    logarithmic, ///< Even knob movement multiplies the value, as suits times and frequencies.
    choice       ///< Whole numbers from 0 that pick from ControlInfo::choices. Songs store the number, so
                 ///< new choices go at the end of the list.
};

struct ControlInfo {
    Control control;
    std::string_view id;   ///< Stored in song files. Never change it once a release has used it.
    std::string_view name; ///< Shown to the person.
    std::string_view unit; ///< Such as "ms", "Hz", "%" or "steps". May be empty.
    double lowest;
    double highest;
    double defaultValue;
    ControlScale scale = ControlScale::linear;
    std::span<const std::string_view> choices = {};
};

/// All controls, in the order of the Control list.
std::span<const ControlInfo> controlTable();

const ControlInfo& controlInfo(Control control);

/// Empty when no control has this id.
std::optional<Control> findControl(std::string_view id);

/// An instrument's settings in the form the sound thread reads: every control has a value in range.
class InstrumentSound {
public:
    /// Fills gaps with defaults and moves values into range. Skips names that the table does not know
    /// and values that are not finite.
    explicit InstrumentSound(const Instrument& instrument = {});

    float operator[](Control control) const { return values[static_cast<std::size_t>(control)]; }

private:
    std::array<float, controlCount> values{};
};

} // namespace iconsequence
