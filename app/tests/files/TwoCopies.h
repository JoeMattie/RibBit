#pragma once

#include "SoundsRig.h"
#include "files/LastFolders.h"
#include "songfile/storage/SpareCopies.h"
#include "songfile/storage/UsedFolders.h"

namespace iconsequence::test {

// Two copies of the app on this computer, each with a folder of its own. The newer one is started.
struct TwoCopies {
    AppFolders in(const juce::File& home) const
    {
        return {.songs = home.getChildFile("Songs"),
                .exports = home.getChildFile("Exports"),
                .sounds = home.getChildFile("Sounds"),
                .recovery = disk.folder.getChildFile("Recovery"),
                .saves = disk.folder.getChildFile("Saves"),
                .home = home,
                .homeInDocuments = disk.folder.getChildFile("Documents/App"),
                .usedHomes = disk.folder.getChildFile("Places/used-homes"),
                .spareSongs = disk.folder.getChildFile("Spare")};
    }
    void saveInOlder(const juce::String& name, const juce::String& contents) const
    {
        const auto song = older.getChildFile("Songs/" + name + ".rib");
        DeskRig::putOnDisk(song, contents);
        const AppFolders folders = in(older);
        const auto home = homeOf(realDisk(), folders);
        REQUIRE(UsedFolders{realDisk(), pathTo(folders.usedHomes)}.savedIn(home, pathTo(song)));
        SpareCopies copies{realDisk(), pathTo(folders.spareSongs), home, userFolders(folders)};
        REQUIRE(copies.keep(pathTo(song), {}));
    }
    void deleteOlder() const { REQUIRE(older.deleteRecursively()); }
    // Another copy of the app that is open at the same time.
    SpareCopies otherApp(const juce::File& home) const
    {
        const AppFolders folders = in(home);
        return {realDisk(), pathTo(folders.spareSongs), homeOf(realDisk(), folders), userFolders(folders)};
    }
    // As a release that notes nothing.
    void putIntoDocuments(const juce::String& name, const juce::String& contents) const
    {
        DeskRig::putOnDisk(in(newer).homeInDocuments.getChildFile(name), contents);
    }

    juce::StringArray keptSounds() const
    {
        juce::StringArray names;
        for (const auto& file : in(newer).spareSongs.findChildFiles(juce::File::findFiles, true, "*.bit"))
            names.add(file.getFileNameWithoutExtension());
        names.sort(false);
        return names;
    }
    // What is in all copies that are kept, one after the other.
    juce::StringArray kept() const
    {
        juce::StringArray contents;
        for (const auto& file : in(newer).spareSongs.findChildFiles(juce::File::findFiles, true, "*.rib"))
            contents.add(file.loadFileAsString());
        contents.sort(false);
        return contents;
    }
    juce::String songInNewer(const juce::String& name) const
    {
        return newer.getChildFile("Songs/" + name + ".rib").loadFileAsString();
    }

    TemporaryFolder disk;
    juce::File older = disk.folder.getChildFile("App 1");
    juce::File newer = disk.folder.getChildFile("App 2");
};

struct Started : DeskRig {
    explicit Started(const TwoCopies& copies) : Started(copies, copies.newer) {}
    Started(const TwoCopies& copies, const juce::File& home) : Started(copies, copies.in(home)) {}
    Started(const TwoCopies&, const AppFolders& folders) : DeskRig(std::make_unique<juce::PropertySet>(), folders)
    {
        desk.start();
        settle();
    }

    void saveSound(const char* name, double value = 0.25)
    {
        REQUIRE(app.ownPresets.save({soundCalled(name, value)}));
        settle();
    }
    juce::String sounds() const
    {
        juce::StringArray names;
        for (const auto& preset : app.ownPresets.all())
            names.add(toText(preset.sound.name));
        return names.joinIntoString(", ");
    }
};

} // namespace iconsequence::test
