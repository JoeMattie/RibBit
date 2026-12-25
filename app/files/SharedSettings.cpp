#include "SharedSettings.h"
#include "../synth/ToText.h"
#include "songfile/format/FileKind.h"

namespace iconsequence {

namespace {
constexpr int pauseBeforeWriting = 1000; // Milliseconds, like the next one.
constexpr int longestWaitForOthers = 1000;

juce::PropertiesFile::Options onlyWhenAsked()
{
    juce::PropertiesFile::Options options;
    options.millisecondsBeforeSaving = -1;
    return options;
}

// Whether there are settings in the file. While another program replaces it by a shorter one, JUCE can take it for
// damaged, because it reads the old file but asks for the length of the new one. So only what stays that way counts.
bool isWhole(juce::PropertiesFile& inFile)
{
    constexpr int tries = 4;
    for (int i = 1; !inFile.isValidFile() || inFile.getAllProperties().size() == 0; ++i) {
        if (i == tries)
            return false;
        juce::Thread::sleep(10);
        inFile.reload();
    }
    return true;
}

void putChanges(const juce::StringPairArray& before, const juce::StringPairArray& now, juce::PropertySet& there)
{
    for (const auto& key : now.getAllKeys())
        if (!before.containsKey(key) || before[key] != now[key])
            there.setValue(key, now[key]);
    for (const auto& key : before.getAllKeys())
        if (!now.containsKey(key))
            there.removeValue(key);
}

juce::String lockFor(const juce::File& file)
{
    return toText(neutralName) + "-settings-" + juce::String::toHexString(file.getFullPathName().hashCode64());
}
} // namespace

SharedSettings::SharedSettings(const juce::File& settingsFile) : file(settingsFile), lock(lockFor(settingsFile))
{
    juce::PropertiesFile inFile{file, onlyWhenAsked()};
    if (isWhole(inFile))
        known = inFile.getAllProperties();
    getAllProperties() = known;
}

SharedSettings::~SharedSettings()
{
    // The last chance, so it also goes on when another copy hangs while it has the lock.
    const auto isMine = lock.enter(longestWaitForOthers);
    write();
    if (isMine)
        lock.exit();
}

void SharedSettings::propertyChanged()
{
    startTimer(pauseBeforeWriting);
}

void SharedSettings::timerCallback()
{
    if (!lock.enter(0))
        return; // It comes again after the same time.
    stopTimer();
    write();
    lock.exit();
}

void SharedSettings::write()
{
    const auto& mine = getAllProperties();
    if (mine == known)
        return;
    juce::PropertiesFile inFile{file, onlyWhenAsked()};
    // One that is gone or damaged gets everything that this copy knows.
    putChanges(isWhole(inFile) ? known : juce::StringPairArray{}, mine, inFile);
    if (inFile.saveIfNeeded())
        known = mine;
}

} // namespace iconsequence
