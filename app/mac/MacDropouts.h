#pragma once

#include <juce_core/juce_core.h>

#include <atomic>
#include <cstdint>
#include <vector>

namespace iconsequence {

// How often macOS says that the sound it wanted from this program came too late.
//
// JUCE listens for the same thing, but up to version 9.0.7 it never passes its count on. For the
// screen's thread only.
class MacDropouts {
public:
    MacDropouts() = default;
    ~MacDropouts();

    // Starts again from 0 on the output that JUCE uses now. Call it after every change of output.
    void follow();

    // -1 while that output is not playing, because macOS then has nothing to count.
    int count() const;

    // The count of the output it follows, playing or not. It stays until follow().
    int countOnOutput() const;

private:
    void stopFollowing();

    std::vector<std::uint32_t> devices; // Core Audio's numbers for them.
    std::atomic<int> total{0};

    JUCE_DECLARE_NON_COPYABLE(MacDropouts)
};

} // namespace iconsequence
