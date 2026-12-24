#include "AppFolders.h"

namespace iconsequence {

namespace {
const juce::String ownFolder = "iConsequence";

juce::File privateData()
{
#if JUCE_WINDOWS
    // Not the folder that Windows copies to other computers, because recovery copies belong to this one.
    return juce::File::getSpecialLocation(juce::File::windowsLocalAppData);
#elif JUCE_MAC
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Application Support");
#else
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
#endif
}
} // namespace

AppFolders AppFolders::ofThisUser()
{
    const auto documents = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile(ownFolder);
    return {.songs = documents.getChildFile("Songs"),
            .exports = documents.getChildFile("Exports"),
            .sounds = documents.getChildFile("Sounds"),
            .recovery = privateData().getChildFile(ownFolder).getChildFile("Recovery"),
            .saves = privateData().getChildFile(ownFolder).getChildFile("Saves")};
}

} // namespace iconsequence
