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
                .effects = home.getChildFile("Effects"),
                .recovery = disk.folder.getChildFile("Recovery"),
                .saves = disk.folder.getChildFile("Saves"),
                .home = home,
                .homeInDocuments = disk.folder.getChildFile("Documents/App"),
                .usedHomes = disk.folder.getChildFile("Places/used-homes"),
                .spareSongs = disk.folder.getChildFile("Spare")};
    }
    void saveInOlder(const juce::String& name, const juce::String& contents) const { saveIn(older, name, contents); }
    void saveInNewer(const juce::String& name, const juce::String& contents) const { saveIn(newer, name, contents); }
    void saveIn(const juce::File& homeFolder, const juce::String& name, const juce::String& contents,
                Disk& itsDisk = realDisk()) const
    {
        saveAs(homeFolder, "Songs/" + name + ".rib", contents, itsDisk);
    }
    void saveAs(const juce::File& homeFolder, const juce::String& nameInHome, const juce::String& contents,
                Disk& itsDisk = realDisk()) const
    {
        const auto song = homeFolder.getChildFile(nameInHome);
        DeskRig::putOnDisk(song, contents);
        const AppFolders folders = in(homeFolder);
        const auto home = homeOf(itsDisk, folders);
        REQUIRE(UsedFolders{itsDisk, pathTo(folders.usedHomes)}.savedIn(home, pathTo(song)));
        SpareCopies copies{itsDisk, pathTo(folders.spareSongs), home, userFolders(folders)};
        REQUIRE(copies.keep(pathTo(song), {}));
    }
    void deleteOlder() const { REQUIRE(older.deleteRecursively()); }
    // Another copy of the app that is open at the same time.
    SpareCopies otherApp(const juce::File& home) const
    {
        const AppFolders folders = in(home);
        return {realDisk(), pathTo(folders.spareSongs), homeOf(realDisk(), folders), userFolders(folders)};
    }
    // The home folders from which the next copy of the app brings songs, the first one first.
    juce::StringArray row() const { return namesIn(in(newer).usedHomes); }
    // Those that have spare copies. They are in a list of their own.
    juce::StringArray rowOfCopies() const { return namesIn(in(newer).spareSongs.getChildFile("homes")); }
    static juce::StringArray namesIn(const juce::File& list)
    {
        const auto used = UsedFolders{realDisk(), pathTo(list)}.newestFirst();
        REQUIRE(used);
        juce::StringArray names;
        for (const auto& each : *used)
            names.add(fileOf(each.home.folder).getFileName() + " " + juce::String(each.turn));
        return names;
    }
    // As a release that notes nothing.
    void putIntoDocuments(const juce::String& name, const juce::String& contents) const
    {
        DeskRig::putOnDisk(in(newer).homeInDocuments.getChildFile(name), contents);
    }

    // The names of all copies of sounds.
    juce::StringArray keptSounds() const { return soundsIn(in(newer).spareSongs); }
    // What is in all copies of songs, one after the other.
    juce::StringArray kept() const { return songsIn(in(newer).spareSongs); }
    // Of those, the ones that the app only keeps, such as those of songs that somebody has deleted in it.
    juce::StringArray soundsPutAside() const { return soundsIn(in(newer).spareSongs.getChildFile("missing")); }
    juce::StringArray songsPutAside() const { return songsIn(in(newer).spareSongs.getChildFile("missing")); }
    juce::String songInNewer(const juce::String& name) const
    {
        return newer.getChildFile("Songs/" + name + ".rib").loadFileAsString();
    }

    static juce::StringArray soundsIn(const juce::File& folder)
    {
        juce::StringArray names;
        for (const auto& file : folder.findChildFiles(juce::File::findFiles, true, "*.bit"))
            names.add(file.getFileNameWithoutExtension());
        names.sort(false);
        return names;
    }
    static juce::StringArray songsIn(const juce::File& folder)
    {
        juce::StringArray contents;
        for (const auto& file : folder.findChildFiles(juce::File::findFiles, true, "*.rib"))
            contents.add(file.loadFileAsString());
        contents.sort(false);
        return contents;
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
