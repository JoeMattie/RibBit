#pragma once

#include "core/model/Instrument.h"
#include "synth/instruments/Waveforms.h"

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string_view>

namespace iconsequence {

/// Every setting an instrument has.
///
/// To add, change or remove a control, edit this list and the table in ControlTable.cpp, in the same
/// order, then use the control in a voice. The song file, undo and the sound engine go by the
/// table and need no change. The app can build its knobs from the table too.
enum class Control {
    waveform,
    soundVolume,
    glideTime,
    arpeggio,
    arpeggio1,
    arpeggio2,
    arpeggio3,
    arpeggio4,
    arpeggio5,
    arpeggioSpeed,
    tune,
    fineTune,
    subLevel,
    subOctave,
    width,
    waveStart,
    filterType,
    cutoff,
    resonance,
    sweepToPitch,
    sweepToCutoff,
    sweepTime,
    attack,
    decay,
    sustain,
    release,
    lengthSync,
    lengthMs,
    lengthSteps,
    chord,
    lfoShape,
    lfoSync,
    lfoHz,
    lfoSteps,
    lfoTarget,
    lfoAmount,
    roll,
    volume,
    pan,
    count
};

inline constexpr std::size_t controlCount = static_cast<std::size_t>(Control::count);

/// How a knob's position turns into a value. See valueAt().
enum class ControlScale {
    linear,
    logarithmic, ///< Even knob movement multiplies the value, as suits times and frequencies.
    squared,     ///< Finer near the bottom, as suits loudness. The lowest value is 0.
    cubed,       ///< Finer near the middle, which is 0. Goes as far down as up.
    whole,       ///< Whole numbers only.
    stops,       ///< The knob goes through ControlInfo::stops, one after the other. Others can be typed.
    choice       ///< Whole numbers from 0 that pick from ControlInfo::choices. Stored as the id of the choice.
};

struct ControlChoice {
    std::string_view id;   ///< Stored in song files, so that choices may be added anywhere in a list.
    std::string_view name; ///< Shown to the person, in UTF-8.
    double amount = 0;     ///< What the choice stands for, when that is a number, such as 4 steps.
    std::string_view alsoCalled = {}; ///< The same in other words, such as 1/4. Shown where there is room.
    bool cameLater = false; ///< A file with it needs a newer version number. See SettingRule::laterChoices.
};

/// A control that only matters while another one has this value.
struct ShownWhen {
    Control control;
    double value;
};

struct ControlInfo {
    Control control;
    std::string_view id;   ///< Stored in song files. Never change it once a release has used it.
    std::string_view name; ///< Shown to the person.
    std::string_view group; ///< Controls that belong together on screen. They are neighbours in the table.
    std::string_view explanation; ///< What it does, in a sentence for the person.
    /// "ms", "Hz", "%", "semitones", "cents", "octaves", "steps", "gain" or "pan". May be empty.
    std::string_view unit = {};
    double lowest = 0;
    double highest = 1;
    double defaultValue = 0;
    /// What a sound from a file has without this control, when that is not defaultValue. See SettingRule.
    std::optional<double> whenMissing = std::nullopt;
    ControlScale scale = ControlScale::linear;
    std::span<const ControlChoice> choices = {};
    bool choicesInView = false; ///< Give every choice a button of its own.
    std::optional<ShownWhen> shownWhen = std::nullopt;
    std::span<const double> stops = {}; ///< From the lowest value to the highest, for ControlScale::stops.
    /// For a number that can be off: the highest one. The end of the knob comes after it and means Off. That is
    /// the value `highest`, and it is stored as "off".
    std::optional<double> offAbove = std::nullopt;
    /// The same with Off at the other end of the knob: the lowest number. Off is the value `lowest`.
    std::optional<double> offBelow = std::nullopt;
    bool ofWholeSound = false; ///< There is one for all oscillators together.
    bool cameLater = false; ///< A file has it only when it is not at its default. See SettingRule.
    bool hidden = false; ///< It has no box among the others on the panel.
};

/// All controls, in the order of the Control list.
std::span<const ControlInfo> controlTable();

const ControlInfo& controlInfo(Control control);

/// What another oscillator can take over from this one: its drawn wave, and all that the table knows but the settings of
/// the whole sound.
ControlValues settingsOfOneOscillator(const ControlValues& settings,
                                      std::span<const ControlInfo> controls = controlTable());

/// Empty when no control has this id.
std::optional<Control> findControl(std::string_view id);

/// Whether this value of a number switches the control off.
bool isOff(const ControlInfo& info, double value);
bool canBeOff(const ControlInfo& info);

/// The range without the end of the knob that means Off.
double lowestNumber(const ControlInfo& info);
double highestNumber(const ControlInfo& info);

/// Its switch, its pitches and its speed, which a file has together or not at all.
bool isOfArpeggiator(Control control);

/// The value of a knob turned this far, from 0 to 1, and the way back. Choices come out whole.
double valueAt(const ControlInfo& info, double position);
double positionOf(const ControlInfo& info, double value);

/// A stored setting as the table counts it: a number moved into range, the number of a choice, or the end of the knob
/// for a number that is "off". A number never comes out as Off.
/// Empty when this version cannot use it.
std::optional<double> valueFrom(const ControlInfo& info, const ControlValue& stored);

/// The way back: the id of a choice, the number itself, or "off".
ControlValue toStore(const ControlInfo& info, double value);

/// The settings of one oscillator in the form the sound thread reads: every control has a value in range. The controls of
/// the whole sound are there too.
class OscillatorSound {
public:
    /// The first oscillator, whose settings are also those of the whole sound.
    OscillatorSound(const ControlValues& settings, Identity soundItBelongsTo);

    /// Any other one.
    OscillatorSound(const ControlValues& settings, const OscillatorSound& first);

    float operator[](Control control) const { return values[static_cast<std::size_t>(control)]; }

    /// The choice of a list, as one of the lists in Choices.h, Waveforms.h and Chords.h.
    template <typename Choice>
    Choice choice(Control control) const
    {
        return static_cast<Choice>(static_cast<int>((*this)[control]));
    }

    /// ControlChoice::amount of the choice of a list.
    double chosenAmount(Control control) const;

    const Wave& wave() const { return *waveToPlay; }

    /// What the wave plays, as wide as Width says. The table is there for as long as this sound is, or longer if
    /// somebody else holds it too.
    const WaveSource& source() const { return toPlay.source; }
    const std::shared_ptr<const WaveTable>& heldTable() const { return toPlay.table; }

    /// Stays the same when a setting changes, and not when another sound is put in the slot.
    Identity identity() const { return sound; }

    // For the sound thread. These allocate nothing.

    /// Gives a control another value, which must be in range. For the wave and its width, use takeWaveFrom().
    void set(Control control, float value) { values[static_cast<std::size_t>(control)] = value; }

    /// Takes over the wave of another one, with its width.
    void takeWaveFrom(const OscillatorSound& other);

    friend bool operator==(const OscillatorSound&, const OscillatorSound&) = default;

private:
    void take(const ControlValues& settings);
    void chooseWave(const ControlValues& settings);

    std::array<float, controlCount> values{};
    const Wave* waveToPlay;
    HeldSource toPlay;
    Identity sound;
};

/// An instrument's settings in the form the sound thread reads. By itself it stands for the first oscillator.
/// Make it away from the sound thread, because it may have to build a waveform first.
class InstrumentSound : public OscillatorSound {
public:
    /// Fills gaps with defaults and moves values into range. Skips ids that the table does not know and
    /// values that it cannot use.
    explicit InstrumentSound(const Instrument& instrument = {});

    /// Counts from 0. Null for one that is off, which the first one never is.
    const OscillatorSound* oscillator(std::size_t index) const;
    OscillatorSound* oscillator(std::size_t index);

    friend bool operator==(const InstrumentSound&, const InstrumentSound&) = default;

private:
    std::array<std::optional<OscillatorSound>, mostOscillators - 1> others;
};

} // namespace iconsequence
