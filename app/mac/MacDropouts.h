#pragma once

#include <juce_core/juce_core.h>

#include <atomic>
#include <cstdint>

namespace iconsequence {

// How often macOS says that the sound it wanted from this program came too late.
//
// JUCE listens for the same thing, but up to version 9.0.7 it never passes its count on. For the
// screen's thread only.
class MacDropouts {
public:
    MacDropouts() = default;
    ~MacDropouts();

    // Starts again from 0 on the output with this name. An empty name follows nothing.
    void follow(const juce::String& deviceName);

    // -1 when macOS cannot tell, because no output with that name is connected.
    int count() const;

private:
    void stopFollowing();

    std::uint32_t device = 0; // Core Audio's number for it. 0 when nothing is followed.
    std::atomic<int> total{0};

    JUCE_DECLARE_NON_COPYABLE(MacDropouts)
};

} // namespace iconsequence
