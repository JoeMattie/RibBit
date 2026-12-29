#pragma once

#include <cstdint>

namespace iconsequence {

/// While there is one, this thread counts a number as 0 when it is too small for the usual form of its type. Filters
/// make many of these while a sound fades away, and some processors take a hundred times as long for each. The app
/// does the same for playback.
class NoTinyNumbers {
public:
    NoTinyNumbers() noexcept;
    ~NoTinyNumbers();
    NoTinyNumbers(const NoTinyNumbers&) = delete;
    NoTinyNumbers& operator=(const NoTinyNumbers&) = delete;

private:
    std::uint64_t before; ///< How the processor worked until then.
};

} // namespace iconsequence
