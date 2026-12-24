#pragma once

#include "core/model/Instrument.h"
#include "synth/instruments/Waveforms.h"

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
enum class Control { waveform, attack, decay, sustain, release, volume, pan, glideTime, count };

inline constexpr std::size_t controlCount = static_cast<std::size_t>(Control::count);

/// How a knob's position turns into a value. See valueAt().
enum class ControlScale {
    linear,
    logarithmic, ///< Even knob movement multiplies the value, as suits times and frequencies.
    squared,     ///< Finer near the bottom, as suits loudness. The lowest value is 0.
    choice       ///< Whole numbers from 0 that pick from ControlInfo::choices. Stored as the id of the choice.
};

struct ControlChoice {
    std::string_view id;   ///< Stored in song files, so that choices may be added anywhere in a list.
    std::string_view name; ///< Shown to the person.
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
    std::span<const ControlChoice> choices = {};
};

/// All controls, in the order of the Control list.
std::span<const ControlInfo> controlTable();

const ControlInfo& controlInfo(Control control);

/// Empty when no control has this id.
std::optional<Control> findControl(std::string_view id);

/// The value of a knob turned this far, from 0 to 1, and the way back. Choices come out whole.
double valueAt(const ControlInfo& info, double position);
double positionOf(const ControlInfo& info, double value);

/// A stored setting as the table counts it: a number moved into range, or the number of a choice.
/// Empty when this version cannot use it.
std::optional<double> valueFrom(const ControlInfo& info, const ControlValue& stored);

/// The way back: the id of a choice, or the number itself.
ControlValue toStore(const ControlInfo& info, double value);

/// An instrument's settings in the form the sound thread reads: every control has a value in range.
/// Make it away from the sound thread, because it may have to build a waveform first.
class InstrumentSound {
public:
    /// Fills gaps with defaults and moves values into range. Skips names that the table does not know
    /// and values that this version cannot use.
    explicit InstrumentSound(const Instrument& instrument = {});

    float operator[](Control control) const { return values[static_cast<std::size_t>(control)]; }

    const WaveTable& wave() const { return *waveToPlay; }

    friend bool operator==(const InstrumentSound&, const InstrumentSound&) = default;

private:
    std::array<float, controlCount> values{};
    const WaveTable* waveToPlay;
};

} // namespace iconsequence
