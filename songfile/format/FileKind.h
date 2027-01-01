#pragma once

#include "core/model/EffectControls.h"

#include <algorithm>
#include <string_view>

namespace iconsequence {

// Nothing here holds the name of the app, so that another name never hides a song.

/// What the app is called where people hardly look: in its private folder, its settings and its files. It never changes
/// once a release has saved songs, or the next one would not find unsaved work.
inline constexpr std::string_view neutralName = "PatternSequencer";

/// Once a release has saved songs, the format stays, and an old ending must go on working in the list of songs, in the
/// windows for files and for a person's own sounds.
struct FileKind {
    std::string_view ending; ///< Other programs use it too. Only the format tells whose file it is.
    std::string_view format; ///< The first field in the file.
    std::string_view noun;   ///< For messages.

    /// The newest version that this app knows. Every release that adds or changes anything in the files, even one synth
    /// control, raises it by 1.
    int version;
    /// The version of a file without anything that came later. Such files have the same fields since then.
    int plainVersion;
    int pulseWidthVersion; ///< Of a file with a pulse of its own width.
    int waveWidthVersion;  ///< Of a file with a width of any other wave. See WaveNames.h for both.
    int oscillatorVersion; ///< Of a file with a sound of more than one oscillator, or with a Volume for all of them.
    int drawnWaveVersion;  ///< Of a file with a sound that has a drawn wave, also when it plays another one.
    /// Of a file with an arp note, or with the settings of the arpeggiator of a sound.
    int arpeggiatorVersion;
    /// Of a file with one of the speeds of the arpeggiator that came later, in a sound or an automation note.
    int laterSpeedVersion;
    int quickLfoVersion; ///< The same for a speed of the LFO of less than half a step.
    /// The oldest version that can still make sense of what we write.
    int oldestReader;
};

inline constexpr int padAssignmentsVersion = 35;
inline constexpr int noteOffsetVersion = 36;
/// Of a song that has Instrument Track Lock Mode on.
inline constexpr int trackLockVersion = 5;
/// Of a song that has automation notes.
inline constexpr int automationVersion = 6;
/// Of a song in which a track sends to an effect, or whose effects are not those of a new song.
inline constexpr int effectsVersion = 9;
/// Of a song with a reverb among its effects.
inline constexpr int reverbVersion = 11;
/// Of a song with a filter among its effects.
inline constexpr int filterVersion = 12;
/// Of a song in which an automation note changes what a track sends to an effect. 13 is that of the later speeds.
inline constexpr int automatedSendsVersion = 14;
/// Of a song with a compressor among its effects.
inline constexpr int compressorVersion = 15;
/// Of a song with an EQ among its effects.
inline constexpr int eqVersion = 16;
// The numbers after it are in EffectControls.h, because automation notes can change the effects.
/// Of a song that says which kept sound an instrument belongs to.
inline constexpr int soundOriginVersion = 22;
/// Of a song with an effect on Master.
inline constexpr int masterEffectsVersion = 22;
/// Of a song in which an automation note changes one of these. They came together.
inline constexpr int automatedMasterEffectsVersion = 22;
/// Of a song in which the volume, MUTE or SOLO of four tracks together is not as in a new one.
/// tremoloVersion and automatedBandTypesVersion came with it.
inline constexpr int trackGroupsVersion = 23;
/// Of a song with an effect for four tracks together, or with an automation note that changes one.
inline constexpr int groupEffectsVersion = 24;
/// A group effect or automation for one in places 5 to 8.
inline constexpr int moreGroupPlacesVersion = 34;
inline constexpr int oldGroupPlaceCount = 4;
/// Of a song with an effect in one of the places of Master that came later, or with an automation note for one. Before,
/// Master had `oldMasterPlaceCount` places.
inline constexpr int moreMasterPlacesVersion = 26;
inline constexpr int oldMasterPlaceCount = 4;
/// Of a song in which an effect goes into another one. It came together with the Sidechain of a compressor.
inline constexpr int effectGoalsVersion = 27;
/// Of a song in which an effect goes to four tracks, or stands on Insert or on Send where it usually does not.
inline constexpr int effectWaysVersion = 29;
/// Of a song that also says which state a kept sound had, because the instrument has other settings by now.
inline constexpr int soundStateVersion = 24;

/// Version 2 of a song has patterns of a few tracks that play together, and says how many rows, tracks and steps there
/// are.
inline constexpr FileKind songFile{".rib", "pattern-song", "song",
    std::max({moreGroupPlacesVersion, tremoloVersion, soundStateVersion, ampVersion, fuzzVersion, filterGainVersion,
              louderTubeDriveVersion, eqTypesVersion, moreMasterPlacesVersion, sidechainVersion,
              effectGoalsVersion, automatedSidechainVersion, pumperSidechainVersion, pumperBassVersion, duckVersion,
              pingPongVersion, tapeVersion, partsOfStepVersion, sweetSpotVersion, automatedSweetSpotVersion,
              effectWaysVersion, padAssignmentsVersion, noteOffsetVersion,
              gateRangeVersion, gateSidechainVersion, freezeVersion, shimmerVersion, filterSlopeVersion,
              filterWobbleVersion, filterFollowVersion, crusherVersion, ampModelVersion, moreAmpModelsVersion,
              automatedAmpModelVersion, eqPartVersion, eqThresholdVersion, bassCutVersion, autoGainVersion,
              distortionVersion, effectMixVersion, tremoloStepsVersion, tubeDriveModesVersion, ampCabMicVersion,
              fuzzOctaveStarveVersion, pumperCurveVersion, ringModVersion, chorusVersion, tinySpeakerVersion, stutterVersion, flangerVersion, vinylVersion}),
    2, 3, 4, 7, 8, 10, 13, partsOfStepVersion, 2};
inline constexpr FileKind soundFile{".bit", "pattern-sound", "sound", 8, 1, 2, 3, 4, 5, 6, 7, 8, 1};
/// Of an effect preset. Its numbers are those of a song with this effect, so a new effect needs none of its own here.
inline constexpr FileKind effectFile{".pedal",        "pattern-effect", "preset",       songFile.version,
                                     effectsVersion, effectsVersion,   effectsVersion, effectsVersion,
                                     effectsVersion, effectsVersion,   effectsVersion, effectsVersion,
                                     effectsVersion};

} // namespace iconsequence
