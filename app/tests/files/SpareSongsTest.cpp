#include "DiskWithOthers.h"
#include "SoundsRig.h"
#include "files/LastFolders.h"

namespace iconsequence::test {

namespace {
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
        SpareCopies copies{realDisk(), pathTo(folders.spareSongs), homeOf(realDisk(), folders), userFolders(folders)};
        REQUIRE(copies.keep(pathTo(song), {}));
    }
    void deleteOlder() const { REQUIRE(older.deleteRecursively()); }
    // Another copy of the app that is open at the same time.
    SpareCopies otherApp(const juce::File& home) const
    {
        const AppFolders folders = in(home);
        return {realDisk(), pathTo(folders.spareSongs), homeOf(realDisk(), folders), userFolders(folders)};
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
    Started(const TwoCopies& copies, const juce::File& home)
        : DeskRig(std::make_unique<juce::PropertySet>(), copies.in(home))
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

const juce::String askedForBus = juce::String{"Bring back "} + questions::quoted("Bus") + "?";
} // namespace

TEST_CASE("spare songs: a song whose folder is gone comes back")
{
    TwoCopies copies;
    copies.saveInOlder("Bus", "bus");
    copies.deleteOlder();
    Started rig{copies};
    REQUIRE(rig.asked() == askedForBus);
    CHECK(rig.askedText().startsWith("This song is no longer in " +
                                     copies.older.getChildFile("Songs").getFullPathName() + ".\n"));
    CHECK(rig.askedText().contains("RibBit has a copy from "));
    CHECK(rig.askedText().endsWith("\nBring back puts the copy into the Songs folder beside the app and replaces no "
                                   "other song."));
    const auto& answers = rig.desk.question()->answers;
    REQUIRE(answers.size() == 3);
    CHECK(answers[1].label == "Delete the copy");
    CHECK(answers[1].askAgain == "Really delete?");
    CHECK(answers[1].losesSomething);
    CHECK(answers[static_cast<size_t>(rig.desk.question()->escape)].label == "Later");

    rig.answer("Bring back");
    CHECK(rig.asked().isEmpty());
    CHECK(copies.songInNewer("Bus") == "bus");
    REQUIRE(rig.desk.songs().size() == 1); // The list shows it at once.
    CHECK(copies.kept() == juce::StringArray{"bus"});
}

TEST_CASE("spare songs: the app says where a song is that has another name now")
{
    TwoCopies copies;
    copies.saveInOlder("Bus", "bus");
    SUBCASE("one song")
    {
        copies.deleteOlder();
        DeskRig::putOnDisk(copies.newer.getChildFile("Songs/Bus.rib"), "another bus");
        Started rig{copies};
        rig.answer("Bring back");
        CHECK(rig.asked() == questions::quoted("Bus") + " is back as " + questions::quoted("Bus 2") + ".");
        CHECK(rig.askedText().contains(copies.newer.getChildFile("Songs").getFullPathName()));
        rig.answer("OK");
        CHECK(rig.asked().isEmpty());
    }
    SUBCASE("one of several")
    {
        copies.saveInOlder("Band/Tram", "tram");
        copies.deleteOlder();
        DeskRig::putOnDisk(copies.newer.getChildFile("Songs/Bus.rib"), "another bus");
        Started rig{copies};
        CHECK(rig.asked() == "Bring back 2 songs?");
        CHECK(rig.askedText().startsWith("These songs are no longer in " +
                                         copies.older.getChildFile("Songs").getFullPathName() +
                                         ".\nRibBit has a copy of each one from when it was last saved.\n"));
        REQUIRE(rig.desk.question()->lines.size() == 2);
        CHECK(rig.desk.question()->lines.joinIntoString("\n").contains("Band/Tram, "));
        rig.answer("Bring back");
        CHECK(rig.asked() == "The songs are back, and some have new names.");
        CHECK(rig.desk.question()->lines == juce::StringArray{"Bus is now Bus 2"});
        CHECK(copies.songInNewer("Band/Tram") == "tram");
    }
    CHECK(copies.songInNewer("Bus") == "another bus");
    CHECK(copies.songInNewer("Bus 2") == "bus");
}

TEST_CASE("spare songs: whoever wants to decide later is asked at the next start")
{
    TwoCopies copies;
    copies.saveInOlder("Bus", "bus");
    copies.deleteOlder();
    {
        Started rig{copies};
        rig.answer("Later");
        CHECK(rig.asked().isEmpty());
    }
    Started rig{copies};
    CHECK(rig.asked() == askedForBus);
    rig.answer("Delete the copy");
    CHECK(rig.asked().isEmpty());
    CHECK(copies.kept().isEmpty());
    CHECK_FALSE(copies.newer.getChildFile("Songs").exists());
}

TEST_CASE("spare songs: the questions about recovered songs come first")
{
    TwoCopies copies;
    copies.saveInOlder("Bus", "bus");
    copies.deleteOlder();
    DeskRig rig{std::make_unique<juce::PropertySet>(), copies.in(copies.newer)};
    LeftCopy left;
    left.title = "Tram";
    rig.keeper->leftCopies.push_back(left);
    rig.desk.start();
    rig.settle();
    REQUIRE(rig.asked().startsWith("Recover "));
    rig.answer("Later");
    CHECK(rig.asked() == askedForBus);
}

TEST_CASE("spare songs: when a song cannot come back, the app says so and tries again")
{
    TwoCopies copies;
    copies.saveInOlder("Bus", "bus");
    copies.deleteOlder();
    const auto inPlaceOfTheFolder = copies.newer.getChildFile("Songs");
    DeskRig::putOnDisk(inPlaceOfTheFolder, "a file");
    Started rig{copies};
    rig.answer("Bring back");
    CHECK(rig.asked() == questions::quoted("Bus") + " could not be brought back.");
    CHECK(rig.askedText().contains("The copy is kept"));
    CHECK(copies.kept() == juce::StringArray{"bus"});
    REQUIRE(inPlaceOfTheFolder.deleteFile());
    SUBCASE("at once")
    {
        rig.answer("Try again");
    }
    SUBCASE("at the next start, without asking")
    {
        rig.answer("Later");
        const Started next{copies};
        CHECK(next.asked().isEmpty());
    }
    rig.settle();
    CHECK(rig.asked().isEmpty());
    CHECK(copies.songInNewer("Bus") == "bus");
}

TEST_CASE("spare songs: when nobody can even look, the app says that the songs are not back")
{
    TwoCopies copies;
    copies.saveInOlder("Bus", "bus");
    copies.deleteOlder();
    Started rig{copies};
    const auto inPlaceOfTheLock = copies.disk.folder.getChildFile("Places/bringing");
    REQUIRE(inPlaceOfTheLock.createDirectory());
    rig.answer("Bring back");
    CHECK(rig.asked() == questions::quoted("Bus") + " could not be brought back.");
    REQUIRE(inPlaceOfTheLock.deleteRecursively());
    rig.answer("Try again");
    CHECK(rig.asked().isEmpty());
    CHECK(copies.songInNewer("Bus") == "bus");
}

TEST_CASE("spare songs: another open copy of the app has answered already")
{
    TwoCopies copies;
    copies.saveInOlder("Bus", "bus");
    copies.deleteOlder();
    Started rig{copies};
    REQUIRE(rig.asked() == askedForBus);
    auto other = copies.otherApp(copies.newer);
    const auto lost = other.nextToBringBack();
    REQUIRE(lost);
    SUBCASE("with Bring back")
    {
        REQUIRE(other.bringBack(*lost).isComplete);
        rig.answer("Bring back");
        CHECK(rig.desk.songs().size() == 1);
    }
    SUBCASE("with Delete the copy")
    {
        REQUIRE(other.drop(*lost) == DiskResult::done);
        rig.answer("Bring back");
        CHECK(rig.desk.songs().empty());
    }
    CHECK(rig.asked().isEmpty());
}

TEST_CASE("spare songs: when the copies cannot be deleted, the app says so and asks again")
{
    TwoCopies copies;
    copies.saveInOlder("Bus", "bus");
    copies.deleteOlder();
    Started rig{copies};
    std::unique_ptr<FolderLock> anotherApp;
    REQUIRE(realDisk().lock(pathTo(copies.in(copies.newer).spareSongs) / "lock", anotherApp) == DiskResult::done);
    rig.answer("Delete the copy");
    CHECK(rig.asked() == "The copy could not be deleted.");
    CHECK(rig.askedText() == "Another program is using it right now.\nThe app asks again at the next start.");
    const auto& answers = rig.desk.question()->answers;
    REQUIRE(answers.size() == 2);
    CHECK(answers[static_cast<size_t>(rig.desk.question()->escape)].label == "Later");
    anotherApp.reset();
    SUBCASE("at once")
    {
        rig.answer("Try again");
        CHECK(rig.asked().isEmpty());
        CHECK(copies.kept().isEmpty());
    }
    SUBCASE("at the next start")
    {
        rig.answer("Later");
        CHECK(rig.asked().isEmpty());
        CHECK(Started{copies}.asked() == askedForBus);
    }
}

TEST_CASE("spare songs: a copy is kept after Save, and goes when the song is deleted in the app")
{
    TwoCopies copies;
    Started rig{copies};
    rig.realRecycleBin = [](const juce::File& file) { return file.deleteFile(); };
    DeskRig::putOnDisk(rig.song("Bus"), "bus"); // The keeper of the test writes no files.
    rig.saveOpenSongAs("Bus");
    rig.settle();
    CHECK(copies.kept() == juce::StringArray{"bus"});
    rig.desk.exportProjectFile();
    rig.settle();
    const auto exported = copies.newer.getChildFile("Exports/Bus.rib");
    DeskRig::putOnDisk(exported, "to pass on");
    rig.windows->choose(exported);
    rig.settle();
    CHECK(copies.kept() == juce::StringArray{"bus"});

    rig.desk.deleteSong(rig.song("Bus"));
    rig.answer("Delete");
    CHECK(copies.kept().isEmpty());
}

TEST_CASE("spare songs: own sounds come back into the list")
{
    TwoCopies copies;
    {
        Started rig{copies, copies.older};
        rig.saveSound("Bass");
    }
    CHECK(copies.keptSounds() == juce::StringArray{"Bass"});

    SUBCASE("one sound")
    {
        copies.deleteOlder();
        Started rig{copies};
        CHECK(rig.asked() == "Bring back the sound " + questions::quoted("Bass") + "?");
        CHECK(rig.askedText().contains("This sound is no longer in " +
                                       copies.older.getChildFile("Sounds").getFullPathName() + "."));
        CHECK(rig.askedText().contains("into the Sounds folder beside the app and replaces no other sound."));
        CHECK(rig.sounds().isEmpty());
        rig.answer("Bring back");
        CHECK(rig.asked().isEmpty());
        CHECK(rig.sounds() == "Bass");
        // The list knows its file.
        REQUIRE(rig.app.ownPresets.remove({"Bass"}));
        rig.settle();
        CHECK(rig.asked().isEmpty());
        CHECK_FALSE(copies.newer.getChildFile("Sounds/Bass.bit").exists());
        CHECK(copies.keptSounds().isEmpty());
    }
    SUBCASE("with songs, and one of each has another name now")
    {
        copies.saveInOlder("Bus", "bus");
        copies.deleteOlder();
        DeskRig::putOnDisk(copies.newer.getChildFile("Songs/Bus.rib"), "another bus");
        Started rig{copies};
        REQUIRE(rig.asked() == "Bring back 1 song and 1 sound?");
        CHECK(rig.askedText().contains("These songs and sounds are no longer in " + copies.older.getFullPathName() +
                                       "."));
        CHECK(rig.askedText().contains("the copies into the Songs and Sounds folders beside the app and replaces no "
                                       "other song or sound."));
        CHECK(rig.desk.question()->lines.joinIntoString("\n").contains("Bass (sound), "));
        rig.saveSound("Bass", 0.75); // While the person still decides.
        rig.answer("Bring back");
        CHECK(rig.asked() == "The songs and sounds are back, and some have new names.");
        CHECK(rig.askedText().contains("Another song or sound has the old name. "));
        CHECK(rig.askedText().contains(copies.newer.getFullPathName() + "."));
        CHECK(rig.desk.question()->lines == juce::StringArray{"Bus is now Bus 2", "Bass (sound) is now Bass 2"});
        CHECK(rig.sounds() == "Bass, Bass 2");
        CHECK(valueOf(rig.app.ownPresets.all()[0].sound) == valueOf(soundCalled("", 0.75)));
        CHECK(valueOf(rig.app.ownPresets.all()[1].sound) == valueOf(soundCalled("")));
    }
}

TEST_CASE("spare songs: the copy of an own sound follows what the person does with it")
{
    TwoCopies copies;
    Started rig{copies};
    rig.saveSound("Bass");
    rig.saveSound("Air");
    CHECK(copies.keptSounds() == juce::StringArray{"Air", "Bass"});
    REQUIRE(rig.app.ownPresets.rename({"Bass"}, "Low bass"));
    rig.settle();
    CHECK(copies.keptSounds() == juce::StringArray{"Air", "Low bass"});
    REQUIRE(rig.app.ownPresets.remove({"Air"}));
    rig.settle();
    CHECK(copies.keptSounds() == juce::StringArray{"Low bass"});
}

TEST_CASE("spare songs: a song that did not go to the Recycle Bin keeps its copy")
{
    TwoCopies copies;
    Started rig{copies};
    rig.recycleBinWorks = false;
    DeskRig::putOnDisk(rig.song("Bus"), "bus");
    rig.saveOpenSongAs("Bus");
    rig.desk.deleteSong(rig.song("Bus"));
    rig.answer("Delete");
    CHECK(copies.kept() == juce::StringArray{"bus"});
}

TEST_CASE("spare songs: what was saved last is kept when the app closes right after it")
{
    TwoCopies copies;
    {
        Started rig{copies};
        DeskRig::putOnDisk(rig.song("Bus"), "bus");
        rig.saveOpenSongAs("Bus");
        rig.edit();
        rig.keeper->holdsSavesBack = true;
        rig.desk.save();
        DeskRig::putOnDisk(rig.song("Bus"), "bus with a roof");
        rig.keeper->endSaveWell(checksumOf("bus"));
        rig.keeper->deliver();
    }
    CHECK(copies.kept() == juce::StringArray{"bus with a roof"});
}

TEST_CASE("spare songs: a file that was cut short does not replace a good copy")
{
    TwoCopies copies;
    {
        Started rig{copies, copies.older};
        rig.saveSound("Bass");
    }
    const auto file = copies.older.getChildFile("Sounds/Bass.bit");
    const auto whole = file.loadFileAsString();
    DeskRig::putOnDisk(file, whole.substring(0, whole.length() / 2));
    {
        const Started rig{copies, copies.older};
    }
    copies.deleteOlder();
    Started rig{copies};
    rig.answer("Bring back");
    CHECK(copies.newer.getChildFile("Sounds/Bass.bit").loadFileAsString() == whole);
}

TEST_CASE("spare songs: a file that only a newer version of the app can open is not damaged, and it is kept")
{
    TwoCopies copies;
    {
        Started rig{copies};
        rig.saveSound("Bass");
    }
    const auto file = copies.newer.getChildFile("Sounds/Bass.bit");
    const auto older = file.loadFileAsString();
    auto newer = older;
    for (const juce::String field : {"\"formatVersion\": ", "\"oldestReader\": "}) {
        REQUIRE(newer.contains(field + "1"));
        newer = newer.replace(field + "1", field + "99");
    }
    DeskRig::putOnDisk(file, newer);
    newer = file.loadFileAsString(); // JUCE writes other line ends.
    const Started rig{copies};
    const auto copiesIn = [&](const char* group) {
        juce::StringArray found;
        for (const auto& copy : copies.in(copies.newer)
                                    .spareSongs.getChildFile(group)
                                    .findChildFiles(juce::File::findFiles, true, "Bass.bit"))
            found.add(copy.loadFileAsString());
        return found;
    };
    CHECK(copiesIn("kept") == juce::StringArray{newer});
    CHECK(copiesIn("missing") == juce::StringArray{older}); // The app did not make the new state.
}

TEST_CASE("spare songs: a person finds the copy of a song that they deleted in Explorer by its name and the date")
{
    TwoCopies copies;
    for (const auto* name : {"Bus", "Tram", "Car"})
        copies.saveInOlder(name, name);
    REQUIRE(copies.older.getChildFile("Songs/Bus.rib").deleteFile());
    const Started rig{copies, copies.older};
    CHECK(rig.asked().isEmpty());
    const auto missing = copies.in(copies.older).spareSongs.getChildFile("missing");
    const auto copyOf = [&](const juce::Time& day) {
        return missing.getChildFile(day.formatted("%Y-%m-%d") + "/Songs/Bus.rib").loadFileAsString();
    };
    const auto now = juce::Time::getCurrentTime();
    CHECK((copyOf(now) == "Bus" || copyOf(now - juce::RelativeTime::minutes(5)) == "Bus")); // It can be midnight.
}

TEST_CASE("spare songs: the copy of a song with 8 tracks has a copy of its own after the save that made it")
{
    TwoCopies copies;
    const Started rig{copies};
    SpareSongs spare{copies.in(copies.newer)};
    const auto wait = [&] {
        while (spare.isWorking())
            deliverMessages();
    };
    SaveEnd end;
    end.saved = true;
    end.file = pathTo(rig.song("Bus"));
    DeskRig::putOnDisk(rig.song("Bus"), "bus");
    end.content = checksumOf("bus");
    spare.saved(end);
    wait();
    REQUIRE(copies.kept() == juce::StringArray{"bus"});
    end.replaced = end.content;
    DeskRig::putOnDisk(rig.song("Bus"), "bus with 16 tracks");
    end.content = checksumOf("bus with 16 tracks");
    end.oldSong = pathTo(rig.song("Bus (8 tracks)"));
    DeskRig::putOnDisk(rig.song("Bus (8 tracks)"), "bus");
    spare.saved(end);
    wait();
    CHECK(copies.kept() == juce::StringArray{"bus", "bus with 16 tracks"});
}

TEST_CASE("spare songs: after several saves that could not be kept, the copy of the state before them goes")
{
    TwoCopies copies;
    Started rig{copies};
    DeskRig::putOnDisk(rig.song("Bus"), "bus");
    rig.saveOpenSongAs("Bus");
    rig.settle();
    SpareSongs spare{copies.in(copies.newer)};
    std::unique_ptr<FolderLock> anotherApp;
    REQUIRE(realDisk().lock(pathTo(copies.in(copies.newer).spareSongs) / "lock", anotherApp) == DiskResult::done);
    SaveEnd end;
    end.saved = true;
    end.file = pathTo(rig.song("Bus"));
    end.content = checksumOf("bus");
    for (const auto* state : {"bus with a roof", "bus with a door"}) {
        end.replaced = end.content;
        end.content = checksumOf(state);
        DeskRig::putOnDisk(rig.song("Bus"), state);
        spare.saved(end);
        while (spare.isWorking())
            deliverMessages();
    }
    CHECK(copies.kept() == juce::StringArray{"bus"});
    anotherApp.reset();
    spare.tryAgain();
    while (spare.isWorking())
        deliverMessages();
    CHECK(copies.kept() == juce::StringArray{"bus with a door"});
}

TEST_CASE("spare songs: when there is no room for more copies, the app says so once")
{
    TwoCopies copies;
    copies.saveInOlder("Long", "long");
    const auto spare = copies.in(copies.older).spareSongs;
    const auto longCopy = spare.findChildFiles(juce::File::findFiles, true, "Long.rib");
    REQUIRE(longCopy.size() == 1);
    DeskRig::putOnDisk(copies.newer.getChildFile("Songs/Long.rib"), "long");        // This one still has room.
    std::filesystem::resize_file(pathTo(longCopy[0]), SpareCopies::usualLimit - 4); // Nobody reads it.
    const auto spareCopyOfBus = [&] { return !spare.findChildFiles(juce::File::findFiles, true, "Bus.rib").isEmpty(); };
    const juce::String title = "No room for more spare copies";
    {
        Started rig{copies};
        CHECK(rig.asked().isEmpty());
        DeskRig::putOnDisk(rig.song("Bus"), "bus");
        rig.saveOpenSongAs("Bus");
        rig.settle();
        CHECK(rig.asked() == title);
        CHECK(rig.askedText().endsWith("Your songs are saved as usual."));
        CHECK_FALSE(spareCopyOfBus());
        SUBCASE("somebody has read it")
        {
            rig.answer("OK");
            rig.edit();
            rig.desk.save();
            rig.settle();
            CHECK(rig.asked().isEmpty());
        }
        SUBCASE("somebody closes the app before they have read it")
        {
            const Started next{copies};
            CHECK(next.asked() == title);
            rig.answer("OK");
        }
    }
    CHECK(Started{copies}.asked().isEmpty());
    REQUIRE(longCopy[0].replaceWithText("long"));
    CHECK(Started{copies}.asked().isEmpty());
    CHECK(spareCopyOfBus());
}

TEST_CASE("spare songs: closing the app does not wait for the first copies of all songs")
{
    TwoCopies copies;
    {
        Started rig{copies};
        DeskRig::putOnDisk(rig.song("Bus"), "bus");
        rig.saveOpenSongAs("Bus");
        rig.settle();
    }
    constexpr int songs = 200;
    for (int number = 0; number < songs; ++number)
        DeskRig::putOnDisk(copies.newer.getChildFile("Songs/" + juce::String{number} + ".rib"), "a song");
    DiskWithOthers slowDisk;
    std::atomic<int> begun = 0;
    slowDisk.beforeMakeFile = [&](const std::filesystem::path&) {
        ++begun;
        juce::Thread::sleep(5);
    };
    {
        SpareSongs spare{copies.in(copies.newer), slowDisk};
        spare.start();
        spare.askAboutLostSongs();
        const auto end = juce::Time::getMillisecondCounter() + 5000;
        while (begun < 5) {
            REQUIRE(juce::Time::getMillisecondCounter() < end);
            deliverMessages();
            juce::Thread::sleep(1);
        }
    }
    CHECK(copies.kept().size() < songs / 2);
    const Started rig{copies};
    CHECK(copies.kept().size() == songs + 1);
}

TEST_CASE("spare songs: a song that was deleted just before the app closes does not come back")
{
    TwoCopies copies;
    {
        Started rig{copies};
        rig.realRecycleBin = [](const juce::File& file) { return file.deleteFile(); };
        DeskRig::putOnDisk(rig.song("Bus"), "bus");
        rig.saveOpenSongAs("Bus");
        rig.settle();
        std::unique_ptr<FolderLock> anotherApp;
        REQUIRE(realDisk().lock(pathTo(copies.in(copies.newer).spareSongs) / "lock", anotherApp) == DiskResult::done);
        rig.desk.deleteSong(rig.song("Bus"));
        rig.answer("Delete");
        CHECK(copies.kept() == juce::StringArray{"bus"});
    }
    CHECK(copies.kept().isEmpty());
}

TEST_CASE("spare songs: when the app cannot write beside itself, songs come back into Documents")
{
    TwoCopies copies;
    copies.saveInOlder("Bus", "bus");
    copies.deleteOlder();
    AppFolders folders = copies.in(copies.newer);
    folders.homeTakesFiles = false;
    DeskRig rig{std::make_unique<juce::PropertySet>(), folders};
    rig.desk.start();
    rig.settle();
    REQUIRE(rig.asked() == askedForBus);
    const auto songs = folders.homeInDocuments.getChildFile("Songs");
    CHECK(rig.askedText().contains(songs.getFullPathName()));
    rig.answer("Bring back");
    CHECK(songs.getChildFile("Bus.rib").loadFileAsString() == "bus");
    CHECK_FALSE(copies.newer.getChildFile("Songs/Bus.rib").exists());
}

TEST_CASE("spare songs: when the app cannot write beside itself, sounds come back into Documents and into the list")
{
    TwoCopies copies;
    {
        Started rig{copies, copies.older};
        rig.saveSound("Bass");
    }
    copies.deleteOlder();
    {
        Started rig{copies};
        rig.saveSound("Bass", 0.75); // One beside the app with the same name.
        rig.answer("Later");
    }
    AppFolders folders = copies.in(copies.newer);
    folders.homeTakesFiles = false;
    const auto sounds = folders.homeInDocuments.getChildFile("Sounds");
    const auto namesIn = [](const DeskRig& rig) {
        juce::StringArray names;
        for (const auto& preset : rig.app.ownPresets.all())
            names.add(toText(preset.sound.name));
        names.sort(false);
        return names.joinIntoString(", ");
    };
    {
        DeskRig rig{std::make_unique<juce::PropertySet>(), folders};
        rig.desk.start();
        rig.settle();
        REQUIRE(rig.asked() == "Bring back the sound " + questions::quoted("Bass") + "?");
        CHECK(rig.askedText().contains("Bring back puts the copy into " + sounds.getFullPathName() + " and"));
        rig.answer("Bring back");
        CHECK(sounds.getChildFile("Bass.bit").existsAsFile());
        CHECK(namesIn(rig) == "Bass, Bass 2");
        REQUIRE(rig.app.ownPresets.save({soundCalled("Air")}));
        rig.settle();
        CHECK(sounds.getChildFile("Air.bit").existsAsFile());
    }
    DeskRig rig{std::make_unique<juce::PropertySet>(), folders};
    rig.settle();
    CHECK(namesIn(rig) == "Air, Bass, Bass 2");
}

TEST_CASE("spare songs: without folders beside the app, nothing is kept")
{
    TwoCopies copies;
    AppFolders folders = copies.in(copies.newer);
    folders.home = juce::File{};
    DeskRig rig{std::make_unique<juce::PropertySet>(), folders};
    rig.desk.start();
    rig.settle();
    DeskRig::putOnDisk(rig.song("Bus"), "bus");
    rig.saveOpenSongAs("Bus");
    rig.settle();
    CHECK_FALSE(folders.spareSongs.exists());
}

} // namespace iconsequence::test
