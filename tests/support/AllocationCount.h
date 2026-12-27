#pragma once

#include <cstddef>

namespace iconsequence {

/// How many times this thread has allocated memory since the program began. Compare it before and
/// after a call to prove that sound thread code allocates nothing. Works in every test program.
std::size_t allocationsOnThisThread() noexcept;

/// The same for how many times it has freed memory.
std::size_t releasesOnThisThread() noexcept;

} // namespace iconsequence
