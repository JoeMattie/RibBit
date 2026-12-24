#include "AppFolders.h"
#include "../synth/ToText.h"
#include "songfile/format/FileKind.h"

namespace iconsequence {

namespace {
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
    const auto documents =
        juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile(ICONSEQUENCE_PRODUCT_NAME);
    const auto ofTheApp = privateData().getChildFile(toText(neutralName));
    return {.songs = documents.getChildFile("Songs"),
            .exports = documents.getChildFile("Exports"),
            .sounds = documents.getChildFile("Sounds"),
            .recovery = ofTheApp.getChildFile("Recovery"),
            .saves = ofTheApp.getChildFile("Saves")};
}

} // namespace iconsequence
