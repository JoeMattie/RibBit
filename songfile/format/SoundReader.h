#pragma once

#include "core/model/Instrument.h"
#include "core/support/Result.h"
#include "songfile/format/FieldReader.h"
#include "songfile/format/FileKind.h"
#include "songfile/format/FileNotes.h"
#include "songfile/format/JsonTree.h"
#include "songfile/format/SoundRules.h"

#include <optional>
#include <string>
#include <string_view>

namespace iconsequence {

// What reading a song and reading a sound have in common.

Error damagedFile(const FileKind& kind);
Error tooBigToOpen(const FileKind& kind);
Error tooBigToSave(const FileKind& kind);

/// Whether the first bytes of a file already show that it cannot be opened. Other programs use our endings for files that
/// can be large. Those need not be read to their end.
std::optional<Error> problemWithBeginning(std::string_view beginning, const FileKind& kind);

/// Takes a text apart. When that fails, error says why.
std::optional<JsonTree> readTree(std::string_view text, const FileKind& kind, std::optional<Error>& error);

/// Reads what every file starts with. Returns an error when this app must not open the file.
std::optional<Error> readHead(FieldReader& file, const FileKind& kind, FileNotes& notes);

/// Reads the fields that a sound has in both kinds of file. The caller adds the fields to the notes. Nothing comes
/// back when its unknown settings are over the limit. It stops there, so that they cannot use up the memory. What the
/// file left out of the arpeggiator is still missing. The caller knows more about that, for fillArpeggiator().
std::optional<Instrument> readSound(FieldReader& fields, const std::string& part, std::string_view defaultName,
                                    const SoundRules& rules, FileNotes& notes);

/// Refuses a sound with an unknown setting that is not JSON, since no app could read the file again.
Status findBrokenSetting(const Instrument& sound);

} // namespace iconsequence
