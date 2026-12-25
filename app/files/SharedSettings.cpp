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
    known = juce::PropertiesFile{file, onlyWhenAsked()}.getAllProperties();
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
    const auto isThere = file.existsAsFile() && inFile.isValidFile();
    putChanges(isThere ? known : juce::StringPairArray{}, mine, inFile);
    if (inFile.saveIfNeeded())
        known = mine;
}

} // namespace iconsequence
