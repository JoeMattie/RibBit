#pragma once

#include "core/support/Result.h"

#include <cstddef>
#include <functional>
#include <span>

namespace iconsequence {

/// Receives a finished file piece by piece, strictly from front to back. An Error stops the export and
/// is passed on. Whoever owns the file on the disk provides it, so export itself never touches that file.
using ByteReceiver = std::function<Status(std::span<const std::byte>)>;

} // namespace iconsequence
