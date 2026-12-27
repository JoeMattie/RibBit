#pragma once

namespace iconsequence {

/// Whether a computer with these addresses of its own is in a network. Without one, it still has some that only count
/// inside it or on one cable. This asks nobody, so a network can be there and the internet behind it not.
bool canLeadOutside(const juce::Array<juce::IPAddress>&);

} // namespace iconsequence
