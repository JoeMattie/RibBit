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

/// A file in songfile/format/tests/version1, written by hand.
std::string versionOneFile(std::string_view name);

/// The text with one part replaced, which must be there exactly once.
std::string with(std::string text, std::string_view old, std::string_view replacement);

/// Any song that passes findProblem(), with names, notes and settings of every kind.
Song randomSong(std::mt19937& random);

/// As many patterns and places as a song can have, a note in every slot, 99 instruments and the longest texts. Each
/// instrument also gets as many unknown settings as the limit allows, when asked.
Song largestSong(bool withUnknownSettings);

/// A setting called "x" that counts this many bytes towards the limit for unknown settings.
UnknownValue unknownSettingOf(std::size_t bytes);

/// This many lists inside each other.
std::string nestedLists(int levels);

} // namespace iconsequence::test
