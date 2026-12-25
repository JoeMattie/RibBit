#pragma once

namespace iconsequence {

// What Finder or Explorer calls the drive with this file, such as "Macintosh HD" or "Backup (E:)". Empty when the
// system does not say.
juce::String driveNameOf(const juce::File&);

} // namespace iconsequence
