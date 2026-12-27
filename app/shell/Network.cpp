#include "Network.h"

#include <algorithm>

namespace iconsequence {

namespace {

bool leadsOutside(const juce::IPAddress& own)
{
    if (own.isIPv6) { // As text, because JUCE keeps the bytes in another order than they are written.
        const int firstPart = own.toString().upToFirstOccurrenceOf(":", false, false).getHexValue32();
        return (firstPart & 0xe000) == 0x2000; // These are for the whole internet.
    }
    const auto& bytes = own.address;
    const bool isOnlyOneCable = bytes[0] == 169 && bytes[1] == 254;
    const bool isForGroup = bytes[0] >= 224; // Windows lists these too, also without a network.
    return bytes[0] != 0 && bytes[0] != 127 && !isOnlyOneCable && !isForGroup;
}

} // namespace

bool canLeadOutside(const juce::Array<juce::IPAddress>& own)
{
    return std::ranges::any_of(own, leadsOutside);
}

} // namespace iconsequence
