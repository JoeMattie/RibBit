#pragma once

namespace iconsequence {

inline int widthOfLine(const juce::Font& font, const juce::String& text)
{
    return juce::GlyphArrangement::getStringWidthInt(font, text) + 1;
}

// As much of a path as fits in one line. Its end tells more than its beginning.
inline juce::String endThatFits(const juce::String& path, const juce::Font& font, int width)
{
    auto shown = path;
    for (int from = 1; from < path.length() && widthOfLine(font, shown) > width; ++from)
        shown = juce::String::fromUTF8("\xe2\x80\xa6") + path.substring(from);
    return shown;
}

} // namespace iconsequence
