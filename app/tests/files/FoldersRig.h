#pragma once

#include "SoundsRig.h"
#include "songfile/format/SoundText.h"

namespace iconsequence::test {

// The person's sounds and their folders, as the list has them and as the disk has them.
struct FoldersRig : SoundsRig {
    FoldersRig() { settle(); }

    // Such as "Custom 1, Drums".
    juce::String shownFolders() const
    {
        juce::StringArray names;
        for (const auto& name : own->folders())
            names.add(shownFolderName(name));
        return names.joinIntoString(", ");
    }

    // Such as "Custom 1/Air, Drums/Kick".
    juce::String shownSounds() const
    {
        juce::StringArray names;
        for (const auto& preset : own->all())
            names.add(shownFolderName(preset.folder) + "/" + toText(preset.sound.name));
        names.sort(false);
        return names.joinIntoString(", ");
    }

    juce::File folderOnDisk(const char* name) const { return folders.sounds.getChildFile(name); }

    // As somebody does it with the mouse, outside the app.
    juce::File putSoundInto(const juce::File& folder, const char* name, double value)
    {
        const auto text = soundToText(soundCalled(name, value), soundRulesOf(controlTable()));
        REQUIRE(text);
        const auto file = folder.getChildFile(name + toText(soundFile.ending));
        REQUIRE(folder.createDirectory().wasOk());
        REQUIRE(file.replaceWithText(toText(text.value()), false, false, nullptr));
        return file;
    }
};

} // namespace iconsequence::test
