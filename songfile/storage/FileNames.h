#pragma once

#include "songfile/format/FileKind.h"

#include <string>
#include <string_view>

namespace iconsequence {

/// A file name made from a title, without an ending. It works on every system, whatever the title is. This is "File
/// names" in docs/spec/saving-and-export.md.
std::string fileNameFor(std::string_view title, std::string_view fallback = "Untitled");

/// Whether a file with this name should be one of these.
bool isNamedLike(const FileKind& kind, std::string_view fileName);

/// The text with small letters for A to Z.
std::string withSmallLetters(std::string_view text);

/// For a name that no other file has.
std::string randomLetters();

} // namespace iconsequence
