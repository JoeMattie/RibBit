#pragma once

namespace iconsequence
{

// Draws a component, without showing it, into a PNG file. Replaces an existing file.
juce::Result savePicture (juce::Component&, const juce::File&);

} // namespace iconsequence
