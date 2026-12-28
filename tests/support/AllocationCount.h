#pragma once

#include <cstddef>

namespace iconsequence {

/// How many times this thread has allocated memory since the program began. Compare it before and
/// after a call to prove that sound thread code allocates nothing. Works in every test program.
/// A map of a song that is made, copied or moved counts everywhere, because it allocates on Windows. See MapCount.h.
std::size_t allocationsOnThisThread() noexcept;

/// The same for how many times it has freed memory.
std::size_t releasesOnThisThread() noexcept;

} // namespace iconsequence
