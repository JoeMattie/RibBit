#pragma once

#include "core/model/Song.h"

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace iconsequence {

/// What a number setting that is switched off has in the file.
inline constexpr std::string_view settingIsOff = "off";

/// The name of the list of oscillators 2 to 4 among the settings of a sound.
inline constexpr std::string_view oscillatorList = "oscillators";

/// What a song file has to know about one control of the synth.
struct SettingRule {
    std::string id;                   ///< Such as "cutoff". It never changes.
    double lowest = 0;                ///< For numbers, in the unit that the control uses.
    double highest = 0;
    bool whole = false;               ///< Such as semitones.
    int partsInOne = 1;               ///< More for a number in halves or tenths, which is whole after that many times.
    bool isStepLength = false;        ///< It is one of the list of WobbleSteps.
    bool canBeOff = false;            ///< settingIsOff is allowed in place of a number.
    bool ofWholeSound = false;        ///< The other oscillators do not have it, such as the glide time.
    /// It came after releases that say that a sound is newer when they do not know a setting. So a file has it only when
    /// it is not what a file without it means, which is whenMissing.
    bool leftOutUnlessChanged = false;
    /// The switch, the pitches and the speed of the arpeggiator belong together. As soon as one of them is not what a
    /// file without them means, a file has them all, and a newer version number. For these, leftOutUnlessChanged is true
    /// as well. Here, whenMissing counts only where the arpeggiator can be heard. See ArpeggiatorUse.h.
    bool ofArpeggiator = false;
    std::vector<std::string> choices; ///< The ids, such as "square". Empty for a number.
    /// Those of the choices that came after releases that know the control. A file with one of them has a newer version
    /// number: FileKind::laterSpeedVersion for the arpeggiator, and FileKind::quickLfoVersion for the LFO.
    std::vector<std::string> laterChoices{};
    ControlValue startingValue;       ///< For a new instrument, and for a setting that is not in Instrument::controls.
    /// For a file that lacks it: how a song sounded before the control existed. It never changes, also when a new
    /// instrument starts with something else.
    ControlValue whenMissing;
};

/// All controls of the synth that this app has.
///
/// The song file may not use the synth, so whoever opens and saves files makes this from the synth's own
/// table. Test it with findProblem().
struct SoundRules {
    std::vector<SettingRule> settings;
    std::vector<std::string> wavesWithWidth{};    ///< The choices of "waveform" that use the setting "width".
    std::vector<std::string> wavesWithoutWidth{}; ///< Those whose width is ignored when a file has one.
    SynthVersion newestSynth{1};
    /// These give the sounds of an older file the settings of today, without a change of what they sound like. The one for
    /// a song also looks after its automation notes. They get finished sounds, because a file has other names for a pulse.
    /// May be empty.
    std::function<Instrument(Instrument)> bringSoundUpToDate{};
    std::function<Song(Song)> bringSongUpToDate{};
    /// Whether a sound of a song from a file sounds a little different after that, so that the person has to know. It
    /// gets the number of the instrument, or 0 for a saved sound and, with an empty song, for one in a file of its own.
    /// May be empty.
    std::function<bool(const Instrument&, const Song&, int)> soundsDifferentNow{};

    const SettingRule* find(std::string_view id) const;
};

/// The rules for each of the other oscillators: those of a sound without the settings of the whole sound, and the switch.
SoundRules rulesOfOscillator(const SoundRules& rules);

/// Whether a value is one of the rule's laterChoices.
bool isLaterChoice(const SettingRule& rule, const ControlValue& value);

/// What a file without the setting means. `arpIsPlayed` is what ArpeggiatorUse says about the instrument.
const ControlValue& valueWhenLeftOut(const SettingRule& rule, bool arpIsPlayed);

/// Whether a file has the settings of the arpeggiator, because one of them is not what it would mean without them.
bool needsArpeggiatorInFile(const ControlValues& settings, const SoundRules& rules, bool arpIsPlayed);

/// Says what is wrong with the rules themselves, such as a default outside its range.
std::optional<std::string> findProblem(const SoundRules& rules);

/// How well a value suits its control.
enum class SettingFit {
    fits,
    unknownChoice, ///< From a newer app. It is kept, and the synth plays its default.
    changed        ///< It was outside the range or of the wrong kind.
};

/// Moves a value to the nearest one that is allowed. One of the wrong kind becomes rule.whenMissing.
SettingFit makeFit(const SettingRule& rule, ControlValue& value);

} // namespace iconsequence
