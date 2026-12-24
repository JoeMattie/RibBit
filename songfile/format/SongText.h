#pragma once

#include "core/model/Song.h"
#include "core/support/Result.h"

#include <string>
#include <string_view>

namespace iconsequence {

/// The contents of a project file. The same song always gives the same text.
std::string songToText(const Song& song);

/// Reads a project file's contents. Never trusts them: wrong, cut short or hostile text gives an Error,
/// and a returned song always passes findProblem().
Result<Song> songFromText(std::string_view text);

} // namespace iconsequence
