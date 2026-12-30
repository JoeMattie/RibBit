#pragma once

#include "core/model/Song.h"
#include "songfile/format/SongText.h"
#include "songfile/format/SoundRules.h"

#include <random>
#include <string>
#include <string_view>

namespace iconsequence::test {

/// The synth's controls as docs/spec/synth-proposal.md lists them. The song file may not use the synth, and
/// this also notices when an id that songs already hold disappears.
const SoundRules& synthRules();

/// What releases knew before a person could draw waves.
SoundRules rulesBeforeDrawnWaves();

/// What releases knew before the control Width: test 43 and all before it.
SoundRules rulesBeforeWidth();

/// What test 54 knew, the first release with an arpeggiator. It had seven speeds, and its new sounds another one.
SoundRules rulesOfTest54();

/// What releases knew that had four oscillators and no arpeggiator.
SoundRules rulesBeforeArpeggiator();

/// What releases knew when only a pulse had a width: tests 44 and 45.
SoundRules rulesBeforeWaveWidth();

/// A file in songfile/format/tests/version1, written by hand. Sample.bit is also a sound of today.
std::string versionOneFile(std::string_view name);

/// The song in songfile/format/tests/version2, not written by our own code. Most songs of today have this version.
std::string sampleSong();

/// A file in songfile/format/tests/version3, made by hand: a song or a sound with a pulse of its own width.
std::string fileWithWidth(std::string_view name);

/// A file in songfile/format/tests/version4, made by hand: a song or a sound with a width of another wave.
std::string fileWithWaveWidth(std::string_view name);

/// The song in songfile/format/tests/version5, made by hand and with a small script, not by our own code. It is
/// sampleSong() with Instrument Track Lock Mode on: 16 instruments, and each note holds the one of its track.
std::string songWithTrackLock();

/// The song in songfile/format/tests/version6, made by hand and with a small script, not by our own code. It is
/// sampleSong() with automation notes in patterns 0 and 3.
std::string songWithAutomation();

/// The song in songfile/format/tests/version9, made by hand and not by our own code. It is sampleSong() with sends on
/// two tracks, a delay in FX 1 and one in FX 8 that is off.
std::string songWithEffects();

/// songWithEffects() with a reverb in FX 8 instead, in the words that a file must have. Not written by our own code.
std::string songWithReverb();
std::string songWithFilter();     ///< The same with a filter.
std::string songWithCompressor(); ///< The same with a compressor.
std::string songWithEq();         ///< The same with an EQ.
std::string songWithTubeDrive();  ///< The same with a tube drive.
std::string songWithAmp();        ///< The same with an amp.
std::string songWithFuzz();       ///< The same with a fuzz.
std::string songWithPumper();     ///< The same with a pumper.
std::string songWithGate();       ///< The same with a gate.
std::string songWithTremolo();    ///< The same with a tremolo.
std::string songWithCrusher();    ///< The same with a crusher.
std::string songWithVinyl();
std::string songWithDistortion(); ///< The same with a distortion.
std::string songWithRingMod();    ///< The same with a ring mod.
std::string songWithChorus();     ///< The same with a chorus.
std::string songWithFlanger();    ///< The same with a flanger.
std::string songWithMaximizer();  ///< With one on Master, in place 1.

/// songWithEffects() with a filter in the second place of Master and a delay in the fourth that is off. Not written by
/// our own code.
std::string songWithMasterEffects();

/// sampleSong() with the volume, MUTE and SOLO of four tracks together, in the words that a file must have. Not written
/// by our own code.
std::string songWithTrackGroups();

/// A file in songfile/format/tests/version7, made with a small script, not by our own code: a song or a sound with four
/// oscillators.
std::string fileWithOscillators(std::string_view name);

/// A file in songfile/format/tests/version8, made with a small script, not by our own code: fileWithOscillators() with
/// two drawn waves. The first oscillator plays its own, and the second one has one and plays a saw.
std::string fileWithDrawnWaves(std::string_view name);

/// A file in songfile/format/tests/arpeggiator, made with a small script, not by our own code: those of version 7 with
/// other settings of the arpeggiator than a new sound has. The song has arp notes, too.
std::string fileWithArpeggiator(std::string_view name);

/// A file in songfile/format/tests/later, made up: a later version could write it.
std::string laterFile(std::string_view name);

/// sampleSong() with a list of one saved sound: the one in Sample.bit, as it stands there.
std::string songWithSavedSound();

/// The writer puts its own version number into the file. The samples stay as they are when that goes up.
std::string withoutAppVersion(const std::string& text);

/// The text with one part replaced, which must be there exactly once.
std::string with(std::string text, std::string_view old, std::string_view replacement);

/// A new song without the EQ on Master, which would give its file a newer version whatever else it holds.
Song songWithoutMasterEffects();

/// Any song that passes findProblem(), with names, notes and settings of every kind.
Song randomSong(std::mt19937& random);

/// As many patterns, places, sounds and automation notes as a song can have, a note in every slot and the longest texts.
/// Each sound also gets as many unknown settings as the limit allows, when asked, and so does the automation.
Song largestSong(bool withUnknownSettings);

/// A setting called "x" that counts this many bytes towards the limit for unknown settings.
UnknownValue unknownSettingOf(std::size_t bytes);

/// This many lists inside each other.
std::string nestedLists(int levels);

} // namespace iconsequence::test
