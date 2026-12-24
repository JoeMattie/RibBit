#pragma once

#include <string_view>

namespace iconsequence {

// Names and explanations in the core are UTF-8. This makes them text for the screen.
inline juce::String toText(std::string_view text)
{
    return juce::String::fromUTF8(text.data(), static_cast<int>(text.size()));
}

} // namespace iconsequence
