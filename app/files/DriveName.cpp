#include "DriveName.h"

namespace iconsequence {

juce::String driveNameOf(const juce::File& file)
{
#if JUCE_WINDOWS
    const auto path = file.getFullPathName();
    if (path.startsWith("\\\\")) // A folder of another computer: \\computer\folder
        return "\\\\" + juce::StringArray::fromTokens(path.substring(2), "\\", {}).joinIntoString("\\", 0, 2);
    const auto letter = path.substring(0, 2);
    const auto label = file.getVolumeLabel();
    return label.isEmpty() ? letter : label + " (" + letter + ")";
#else
    // The system has names of its own for the parts of the drive that it started from. Finder shows only this one.
    const juce::File otherDrives{"/Volumes"};
    if (file.isAChildOf(otherDrives))
        return file.getRelativePathFrom(otherDrives).upToFirstOccurrenceOf("/", false, false);
    return juce::File{"/"}.getVolumeLabel();
#endif
}

} // namespace iconsequence
