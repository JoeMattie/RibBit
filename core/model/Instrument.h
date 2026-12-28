#pragma once

#include "core/model/DrawnWave.h"
#include "core/model/Identity.h"
#include "core/model/Values.h"
#include "core/support/MapCount.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <string_view>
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

/// The value of one setting: a number, or the id of a choice, such as "square". Only drawnWaveSetting has a drawn wave.
using ControlValue = std::variant<double, std::string, UnknownValue, DrawnWave>;

using ControlValues = std::map<std::string, ControlValue>;

inline constexpr std::size_t mostOscillators = 4;

/// The setting that switches one of the other oscillators "on" or "off". The first one is always on and has none.
inline constexpr std::string_view oscillatorSwitch = "oscillator";
inline constexpr std::string_view oscillatorIsOn = "on";
inline constexpr std::string_view oscillatorIsOff = "off";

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
    /// Of the first oscillator and of the whole sound.
    ControlValues controls;
    /// Oscillators 2 to 4, each with the settings that a sound has, but for those of the whole sound. One that is off
    /// keeps them. One that was never on has none at all, not even the switch.
    std::array<ControlValues, mostOscillators - 1> otherOscillators{};
    /// Belongs to the number in the song and not to the sound, so a file with only a sound does not have it.
    /// Without one, the number has its default colour.
    std::optional<OwnColour> colour{};

    /// Tells whether this is still the same sound. It stays when a setting or the name changes. Whoever
    /// puts another sound in its place gives that one an Identity() of its own.
    Identity sound{};
    /// Stands for the kept sound that the instrument belongs to. Which one that is, only the app knows. Whoever lets the
    /// same instrument belong to another one gives it an Identity() here, so that Undo brings back the old one.
    Identity origin{};
    MapCount mapCount{};

    /// Compares what is saved, so not the identities.
    friend bool operator==(const Instrument& one, const Instrument& other)
    {
        return std::tie(one.name, one.isDrum, one.synthVersion, one.controls, one.otherOscillators, one.colour)
            == std::tie(other.name, other.isDrum, other.synthVersion, other.controls, other.otherOscillators,
                        other.colour);
    }
};

/// The settings of one oscillator, 0 for the first. Those of the whole sound stand with the first one's.
inline const ControlValues& settingsOf(const Instrument& sound, std::size_t oscillator)
{
    return oscillator == 0 ? sound.controls : sound.otherOscillators.at(oscillator - 1);
}

/// Whether any but the first was ever on.
inline bool hasOtherOscillators(const Instrument& sound)
{
    return std::ranges::any_of(sound.otherOscillators, [](const ControlValues& oscillator) { return !oscillator.empty(); });
}

/// The drawn wave of an oscillator, also while it plays another one. Null without one.
inline const DrawnWave* drawnWaveIn(const ControlValues& settings)
{
    const auto position = settings.find(std::string(drawnWaveSetting));
    return position == settings.end() ? nullptr : std::get_if<DrawnWave>(&position->second);
}

/// Whether one of the other oscillators plays.
inline bool isOn(const ControlValues& oscillator)
{
    const auto position = oscillator.find(std::string(oscillatorSwitch));
    return !oscillator.empty()
        && (position == oscillator.end() || position->second != ControlValue(std::string(oscillatorIsOff)));
}

} // namespace iconsequence
