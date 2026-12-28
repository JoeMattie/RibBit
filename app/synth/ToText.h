#pragma once

#include <string_view>

namespace iconsequence {

// Names and explanations in the core are UTF-8. This makes them text for the screen.
inline juce::String toText(std::string_view text)
{
    return juce::String::fromUTF8(text.data(), static_cast<int>(text.size()));
}

// For a name in a message, so that the words around it are still there.
inline juce::String shortened(const juce::String& longName, int mostLetters)
{
    return longName.length() <= mostLetters
               ? longName
               : longName.substring(0, mostLetters - 1).trimEnd() + juce::String::fromUTF8("…");
}

} // namespace iconsequence
