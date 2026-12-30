#pragma once

#include "core/model/Effects.h"
#include "core/model/Instrument.h"

#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace iconsequence {

/// The version of a song in which an automation note changes a setting of an effect, and the same for a switch or a
/// choice, such as On, and for a band of an EQ. An effect that came later has one number for itself and its settings.
/// Changes that come out together share a number, as a gate and a maximizer do. Once it is out, no other change of the
/// songs may have it. FileKind.h has the others.
inline constexpr int automatedSettingsVersion = 17;
inline constexpr int automatedSwitchesVersion = 18;
inline constexpr int automatedBandsVersion = 19;
/// The same for a song with a pumper among its effects, and for a note that changes one.
inline constexpr int pumperVersion = 20;
/// The same for a tube drive.
inline constexpr int tubeDriveVersion = 21;
/// The same for a gate.
inline constexpr int gateVersion = 22;
/// The same for a maximizer. It came together with the effects on Master, where alone it can stand.
inline constexpr int maximizerVersion = 22;
/// The same for a tremolo.
inline constexpr int tremoloVersion = 23;
/// The same for a note that makes the first band of an EQ a Bell, a High pass or a Low shelf, or the last one a Bell, a
/// Low pass or a High shelf.
inline constexpr int automatedBandTypesVersion = 23;
/// The same for an amp and a fuzz. Whatever else comes out together with them can share this number.
inline constexpr int ampVersion = 25;
inline constexpr int fuzzVersion = ampVersion;
/// The same for an amp whose Sweet spot is not where it is at the start.
inline constexpr int sweetSpotVersion = 28;
/// Of a song with a note that changes it. It came one release later.
inline constexpr int automatedSweetSpotVersion = 29;
/// The same for an amp that is another model than at the start.
inline constexpr int ampModelVersion = 29;
/// The same for the second group of amp models (American clean, American tweed, British chime).
inline constexpr int moreAmpModelsVersion = 30;
/// Of a song with a note that changes the model of an amp. It came one release later than the first models.
inline constexpr int automatedAmpModelVersion = 30;
/// The same for a filter with a Gain, and for a note that changes it.
inline constexpr int filterGainVersion = 25;
/// The same for a tube drive with a Volume above the one at which it ended before.
inline constexpr int louderTubeDriveVersion = 25;
inline constexpr TubeDriveVolume oldTopOfTubeDrive{24};
/// The same for a song in which a band of an EQ has any other type, another slope than 12 or a shift, or gets it from a
/// note. Until then, the bands in the middle were always a Bell. See BandNames.h.
inline constexpr int eqTypesVersion = 26;
/// Of a song with a compressor that has a Mix below 100% or a Sidechain.
inline constexpr int sidechainVersion = 27;
/// Of a song with a note that changes one of the two. It came one release later.
inline constexpr int automatedSidechainVersion = 28;
/// Of a song with a pumper that has a Sidechain, or with a note that changes it.
inline constexpr int pumperSidechainVersion = 28;
/// The same for Bass only.
inline constexpr int pumperBassVersion = 28;
/// Of a song with a delay or a reverb that has a Duck, or with a note that changes one.
inline constexpr int duckVersion = 28;
/// Of a song with a delay that has Ping-pong, or with a note that changes it.
inline constexpr int pingPongVersion = 28;
/// Of a song with a delay that has a Tape, or with a note that changes it.
inline constexpr int tapeVersion = 28;
/// The same for a song in which something of an effect takes a part of a step, such as 1/3 or 1 1/2, or gets that from
/// a note. Until then, there were only whole steps. See StepLength.
inline constexpr int partsOfStepVersion = 28;
/// Of a song with a gate that has a Range below Full, or with a note that changes it.
inline constexpr int gateRangeVersion = 29;
/// The same for a gate with a Sidechain.
inline constexpr int gateSidechainVersion = 29;
/// Of a song with a note that switches the Freeze of a reverb.
inline constexpr int freezeVersion = 29;
/// Of a song with a reverb that has a Shimmer.
inline constexpr int shimmerVersion = freezeVersion;
/// The same for a filter with 24 dB per octave.
inline constexpr int filterSlopeVersion = 29;
/// And for one with Wobble, or with another start value of what belongs to it.
inline constexpr int filterWobbleVersion = 29;
/// The same for one with Follow or a Sidechain.
inline constexpr int filterFollowVersion = 29;
/// Of a song with a crusher.
inline constexpr int crusherVersion = 29;
/// Of a song with an EQ band on Middle or Sides, or with a note that changes that.
inline constexpr int eqPartVersion = 30;
/// Of a song with an EQ band that has a Threshold, or with a note that changes it.
inline constexpr int eqThresholdVersion = 30;
/// Of a song with a compressor that has a Bass cut, or with a note that changes it.
inline constexpr int bassCutVersion = 30;
/// The same for Auto Gain.
inline constexpr int autoGainVersion = 30;
/// Of a song with an effect whose row Mix is below 100%, or with a note that changes it.
inline constexpr int effectMixVersion = 31;
/// Of a song with a tube drive that has Clean bass or another mode than Tube, or with a note that changes either.
inline constexpr int tubeDriveModesVersion = 31;
/// Of a song with a distortion effect, or with a note that changes it.
inline constexpr int distortionVersion = 31;
/// Of a song with a tremolo that uses the 16-step rhythm or has non-default step settings, or a note that switches Steps.
inline constexpr int tremoloStepsVersion = 31;
/// Of a song with an amp whose Box or Mic is not Standard / Near center, or with a note that changes either.
inline constexpr int ampCabMicVersion = 31;
/// Of a song with a fuzz that has Octave or Starve above 0%, or with a note that changes either.
inline constexpr int fuzzOctaveStarveVersion = 31;
/// Of a song with a pumper that uses an own custom curve.
inline constexpr int pumperCurveVersion = 32;
/// Of a song with a ring mod effect, or with a note that changes it.
inline constexpr int ringModVersion = 33;
/// Of a song with a chorus effect, or with a note that changes it.
inline constexpr int chorusVersion = 33;
inline constexpr int tinySpeakerVersion = 33;
inline constexpr int stutterVersion = 33;
/// Of a song with a flanger effect, or with a note that changes it.
inline constexpr int flangerVersion = 33;
inline constexpr int vinylVersion = 33;

/// How Glide gets a setting to its new value.
enum class SlideBy {
    jump, ///< Not at all. A time between echoes changes on the step, with a short fade, or their pitch would bend. The
          ///< same goes for switches and choices.
    even,
    octaves ///< For a frequency, how fast something is or the Q of a band, so that it moves evenly for the ear, as its
            ///< slider does.
};

/// One setting of an effect that automation notes can change. The song file, the sound and the app all go by these. Its
/// value is a whole number, as in the song, also for a switch or a choice, where it counts the words from 0.
struct EffectControl {
    std::string_view kind;    ///< The effect, as the song file calls it: "filter".
    std::string_view setting; ///< The same for the setting: "cutoff". For a band of an EQ: "band.2.gain".
    int lowest;
    int highest;
    SlideBy slides;
    /// The first version of a song in which a note could change it. A new one gets a number of its own, or an older app
    /// would not say that the song is newer.
    int songVersion;

    std::optional<int> (*valueIn)(const Effect&); ///< Empty when no effect of this kind stands there.
    void (*write)(Effect&, int);                  ///< Does nothing then.
    int partsInOne = 1; ///< More for a value in halves or tenths. The song file and a note have the number itself.
    std::span<const std::string_view> words{}; ///< What a note holds instead of a number, such as "off" and "on".
    /// The value is a place in a list of times, and a note has the number of steps. It is the one of WobbleSteps, which
    /// begins with the one of StepLength, where all others end.
    bool isStepLength = false;
    bool canBeOff = false; ///< `lowest` means Off, stored as "off"; `lowest + 1` to `highest` are numbers.
    int lowestActive = 0;  ///< Above 0 when 0 means Off and octaves slide from this floor instead.

    /// What a note holds for this value, such as 1.5 for 15 tenths.
    ControlValue stored(int value) const;
    /// The way back. Empty for anything that the setting cannot be.
    std::optional<int> from(const ControlValue& stored) const;
};

inline constexpr std::size_t effectControlCount = 225;

/// The settings of each kind in the order that they have on screen.
std::span<const EffectControl, effectControlCount> effectControls();

/// The place in effectControls(). Empty for something that this app does not know.
std::optional<std::size_t> findEffectControl(std::string_view kind, std::string_view setting);

} // namespace iconsequence
