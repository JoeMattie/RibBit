#include "DiskWithOthers.h"
#include "RealRig.h"
#include "TwoCopies.h"
#include "songfile/format/EffectText.h"
#include "songfile/storage/FolderNote.h"

namespace iconsequence::test {

namespace {
const juce::String askedForBus = juce::String{"Bring back "} + questions::quoted("Bus") + "?";

juce::StringArray namesAndContentsIn(const juce::File& folder)
{
    juce::StringArray files;
    for (const auto& file : folder.findChildFiles(juce::File::findFiles, true))
        files.add(file.getRelativePathFrom(folder) + ": " + file.loadFileAsString());
    files.sort(false);
    return files;
}

// For the log of a wait that ran out. The app keeps both to itself, but a template that is instantiated explicitly may
// name private members.
juce::String diskWorkOf(const SongDesk&);
std::size_t putOffBy(const SongDesk&);

template <auto background, auto noting, auto sound, auto spare, auto looksForFile, auto leftCopies, auto notDone>
struct InsideDesk {
    friend juce::String diskWorkOf(const SongDesk& desk)
    {
        juce::StringArray work;
        const auto addIf = [&work](bool isRunning, const char* name) {
            if (isRunning)
                work.add(name);
        };
        addIf((desk.*background).isRunning(), "background");
        addIf((desk.*noting).isRunning(), "noting");
        addIf((desk.*sound)->isWorking(), "sound");
        addIf((desk.*spare).isWorking(), "spare");
        addIf(desk.*looksForFile > 0, "looksForFile");
        addIf(desk.*leftCopies, "lookingForLeftCopies");
        if (work.isEmpty())
            return desk.isLookingAtDisk() ? "one that is not listed here" : "none";
        return work.joinIntoString(", ");
    }
    friend std::size_t putOffBy(const SongDesk& desk) { return ((desk.*spare).*notDone).size(); }
};
template struct InsideDesk<&SongDesk::background, &SongDesk::noting, &SongDesk::sound, &SongDesk::spare,
                           &SongDesk::looksForFile, &SongDesk::lookingForLeftCopies, &SpareSongs::notDone>;

juce::uint32 millisecondsToNextTry(juce::uint32 start)
{
    constexpr juce::uint32 betweenTries = 30'000; // As in SpareSongs::start().
    return betweenTries - (juce::Time::getMillisecondCounter() - start) % betweenTries;
}
} // namespace

TEST_CASE("spare songs: a song whose folder is gone comes back")
{
    TwoCopies copies;
    copies.saveInOlder("Bus", "bus");
    copies.deleteOlder();
    Started rig{copies};
    REQUIRE(rig.asked() == askedForBus);
    rig.browse();
    CHECK(rig.askedText().startsWith("This song is no longer in " +
                                     copies.older.getChildFile("Songs").getFullPathName() + ".\n"));
    CHECK(rig.askedText().contains("The app has a copy from "));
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
    CHECK(rig.shown() == "Bus"); // The list shows it at once.
    CHECK(copies.kept() == juce::StringArray{"bus"});
}

TEST_CASE("spare songs: the question names the folder into which the songs really go")
{
    TwoCopies copies;
    AppFolders folders = copies.in(copies.newer);
    copies.saveAs(copies.older, "Gigs/Bus.rib", "bus");
    auto from = copies.older.getChildFile("Gigs");
    auto to = copies.newer.getChildFile("Gigs");
    juce::String place = "the copy into the folder " + questions::quoted("Gigs") + " beside the app";
    SUBCASE("another folder beside Songs") {}
    SUBCASE("another folder beside Songs, and the app cannot write beside itself")
    {
        folders.homeTakesFiles = false;
        to = folders.homeInDocuments.getChildFile("Gigs");
        place = "the copy into " + to.getFullPathName();
    }
    SUBCASE("several folders")
    {
        copies.saveInOlder("Tram", "tram");
        from = copies.older;
        place = "the copies into the folder of the app";
    }
    copies.deleteOlder();
    Started rig{copies, folders};
    REQUIRE(rig.asked().startsWith("Bring back "));
    CHECK(rig.askedText().contains(" no longer in " + from.getFullPathName() + ".\n"));
    CHECK(rig.askedText().endsWith("\nBring back puts " + place + " and replaces no other song."));
    rig.answer("Bring back");
    CHECK(to.getChildFile("Bus.rib").loadFileAsString() == "bus");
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
                                         ".\nThe app has a copy of each one.\n"));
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
        CHECK(copies.songInNewer("Bus") == "bus");
    }
    SUBCASE("with Delete the copy")
    {
        REQUIRE(other.drop(*lost) == DiskResult::done);
        rig.answer("Bring back");
        CHECK_FALSE(copies.newer.getChildFile("Songs/Bus.rib").exists());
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
    CHECK(rig.askedText() == "Another program is using it right now.\nThe app asks again later.");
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

TEST_CASE("spare songs: a copy is kept after Save, and put aside when the song is deleted in the app")
{
    TwoCopies copies;
    Started rig{copies};
    rig.realRecycleBin = [](const juce::File& file) { return file.deleteFile(); };
    DeskRig::putOnDisk(rig.song("Bus"), "bus"); // The keeper of the test writes no files.
    rig.saveOpenSongAs("Bus");
    rig.settle();
    rig.desk.newSong();
    rig.settle();
    CHECK(copies.kept() == juce::StringArray{"bus"});
    rig.desk.exportProjectFile();
    rig.settle();
    const auto exported = copies.newer.getChildFile("Exports/Bus.rib");
    DeskRig::putOnDisk(exported, "to pass on");
    rig.windows->choose(exported);
    rig.settle();
    CHECK(copies.kept() == juce::StringArray{"bus"});

    CHECK(copies.songsPutAside().isEmpty());
    rig.askToDelete(rig.song("Bus"));
    rig.answer("Delete");
    CHECK(copies.kept() == juce::StringArray{"bus"});
    CHECK(copies.songsPutAside() == copies.kept());
}

TEST_CASE("spare songs: a song that was deleted in the app is in no question of a later start")
{
    TwoCopies copies;
    {
        Started rig{copies, copies.older};
        rig.realRecycleBin = [](const juce::File& file) { return file.deleteFile(); };
        DeskRig::putOnDisk(rig.song("Bus"), "bus");
        rig.saveOpenSongAs("Bus");
        rig.settle();
        rig.desk.newSong();
        rig.settle();
        rig.saveSound("Bass");
        rig.askToDelete(rig.song("Bus"));
        rig.answer("Delete");
        REQUIRE(rig.app.ownPresets.remove({"Bass"}));
        rig.settle();
    }
    CHECK(copies.songsPutAside() == juce::StringArray{"bus"});
    CHECK(copies.soundsPutAside() == juce::StringArray{"Bass"});
    SUBCASE("in the same folder")
    {
        const Started rig{copies, copies.older};
        CHECK(rig.asked().isEmpty());
    }
    SUBCASE("in a new copy of the app")
    {
        const Started rig{copies};
        CHECK(rig.asked().isEmpty());
    }
    SUBCASE("in a new copy of the app, and the old folder is gone")
    {
        copies.deleteOlder();
        const Started rig{copies};
        CHECK(rig.asked().isEmpty());
    }
}

TEST_CASE("spare songs: a song beside the app has its copy also when new ones go into Documents")
{
    TwoCopies copies;
    AppFolders folders = copies.in(copies.newer);
    folders.homeTakesFiles = false; // Such as when only the folder Exports is read-only.
    {
        Started rig{copies, folders};
        rig.realRecycleBin = [](const juce::File& file) { return file.deleteFile(); };
        DeskRig::putOnDisk(rig.song("Bus"), "bus");
        rig.saveOpenSongAs("Bus");
        rig.settle();
        CHECK(copies.kept() == juce::StringArray{"bus"});
        const auto tram = folders.homeInDocuments.getChildFile("Songs/Tram.rib");
        DeskRig::putOnDisk(tram, "tram");
        rig.desk.saveAs();
        rig.settle();
        rig.windows->choose(tram);
        rig.settle();
        CHECK(copies.kept() == juce::StringArray{"bus", "tram"});
    }
    SUBCASE("the folder beside the app is gone")
    {
        REQUIRE(copies.newer.deleteRecursively());
        Started rig{copies, copies.older};
        rig.answer("OK"); // Tram has come from Documents.
        CHECK(rig.asked() == askedForBus);
    }
    SUBCASE("the song is deleted in the app")
    {
        Started rig{copies, folders};
        rig.realRecycleBin = [](const juce::File& file) { return file.deleteFile(); };
        rig.desk.newSong();
        rig.settle();
        rig.askToDelete(rig.song("Bus"));
        rig.answer("Delete");
        CHECK(copies.songsPutAside() == juce::StringArray{"bus"});
    }
}

TEST_CASE("spare songs: when the app cannot read one of its own lists, it says so and looks again")
{
    TwoCopies copies;
    copies.saveInOlder("Bus", "bus");
    const auto folders = copies.in(copies.newer);
    juce::File list;
    SUBCASE("the one of the folders that were used")
    {
        list = folders.usedHomes;
    }
    SUBCASE("the one of the songs that were deleted")
    {
        list = folders.spareSongs.getChildFile("given-up");
        DeskRig::putOnDisk(list, "");
    }
    const auto start = [&](DeskRig& rig) {
        rig.spareDisk.beforeRead = [path = pathTo(list)](const std::filesystem::path& file) {
            return file == path ? std::optional{DiskResult::notAllowed} : std::nullopt;
        };
        rig.desk.start();
        rig.settle();
        CHECK(rig.asked() == "The app cannot read one of its own lists.");
        CHECK(rig.askedText().contains("So the app cannot tell whether a song is missing here."));
    };
    {
        DeskRig rig{std::make_unique<juce::PropertySet>(), folders};
        start(rig);
        rig.answer("Later");
        CHECK(rig.asked().isEmpty());
        rig.browse();
        CHECK(rig.shown().isEmpty()); // The app goes on, and nothing came over.
        rig.edit();
    }
    DeskRig rig{std::make_unique<juce::PropertySet>(), folders}; // The next start looks again.
    start(rig);
    rig.answer("Try again");
    CHECK(rig.asked() == "The app cannot read one of its own lists.");
    rig.spareDisk.beforeRead = nullptr;
    rig.answer("Try again");
    CHECK(rig.asked() == "Brought over 1 song.");
    CHECK(copies.songInNewer("Bus") == "bus");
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
        CHECK(copies.soundsPutAside() == juce::StringArray{"Bass"});
        CHECK(copies.keptSounds() == copies.soundsPutAside());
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

TEST_CASE("spare songs: own presets for effects come back into their folders")
{
    const auto text = [](const char* name) { return toText(effectToText({name, Delay{}}).value()); };
    const auto deep = text("Deep");
    TwoCopies copies;
    copies.saveAs(copies.older, "Effects/Delay/Deep.pedal", deep);
    const auto isBack = [&] {
        return copies.newer.getChildFile("Effects/Delay/Deep.pedal").loadFileAsString() == deep;
    };

    SUBCASE("one preset")
    {
        copies.deleteOlder();
        Started rig{copies};
        CHECK(rig.asked() == "Bring back the preset " + questions::quoted("Delay/Deep") + "?");
        CHECK(rig.askedText().contains("This preset is no longer in " +
                                       copies.older.getChildFile("Effects").getFullPathName() + "."));
        CHECK(rig.askedText().contains("into the Effects folder beside the app and replaces no other preset."));
        rig.answer("Bring back");
        CHECK(rig.asked().isEmpty());
        CHECK(isBack());
    }
    SUBCASE("with a song and a sound")
    {
        {
            Started rig{copies, copies.older};
            rig.saveSound("Bass");
        }
        copies.saveInOlder("Bus", "bus");
        copies.deleteOlder();
        DeskRig::putOnDisk(copies.newer.getChildFile("Effects/Delay/Deep.pedal"), text("Another"));
        Started rig{copies};
        CHECK(rig.asked() == "Bring back 1 song, 1 sound and 1 preset?");
        CHECK(rig.askedText().contains("the copies into the Songs, Sounds and Effects folders beside the app and "
                                       "replaces no other song, sound or preset."));
        rig.answer("Bring back");
        CHECK(rig.asked() == "The songs, sounds and presets are back, and some have new names.");
        CHECK(rig.desk.question()->lines == juce::StringArray{"Delay/Deep (preset) is now Delay/Deep 2"});
        CHECK(copies.newer.getChildFile("Effects/Delay/Deep 2.pedal").loadFileAsString() == deep);
    }
    SUBCASE("a file that was cut short does not replace the good copy")
    {
        DeskRig::putOnDisk(copies.older.getChildFile("Effects/Delay/Deep.pedal"), deep.substring(0, deep.length() / 2));
        {
            const Started rig{copies, copies.older};
        }
        copies.deleteOlder();
        Started rig{copies};
        rig.answer("Bring back");
        CHECK(isBack());
    }
    SUBCASE("into Documents, when the app cannot write beside itself")
    {
        copies.deleteOlder();
        AppFolders folders = copies.in(copies.newer);
        folders.homeTakesFiles = false;
        const auto effects = folders.homeInDocuments.getChildFile("Effects");
        DeskRig rig{std::make_unique<juce::PropertySet>(), folders};
        rig.desk.start();
        rig.settle();
        CHECK(rig.askedText().contains("Bring back puts the copy into " + effects.getFullPathName() + " and"));
        rig.answer("Bring back");
        CHECK(effects.getChildFile("Delay/Deep.pedal").loadFileAsString() == deep);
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
    CHECK(copies.keptSounds() == juce::StringArray{"Air", "Bass", "Low bass"});
    CHECK(copies.soundsPutAside() == juce::StringArray{"Bass"});
    REQUIRE(rig.app.ownPresets.remove({"Air"}));
    rig.settle();
    CHECK(copies.keptSounds() == juce::StringArray{"Air", "Bass", "Low bass"});
    CHECK(copies.soundsPutAside() == juce::StringArray{"Air", "Bass"});
}

TEST_CASE("spare songs: a song that did not go to the Recycle Bin keeps its copy")
{
    TwoCopies copies;
    Started rig{copies};
    rig.recycleBinWorks = false;
    DeskRig::putOnDisk(rig.song("Bus"), "bus");
    rig.saveOpenSongAs("Bus");
    rig.settle();
    rig.desk.newSong();
    rig.settle();
    rig.askToDelete(rig.song("Bus"));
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

namespace {
// The app's own part about spare copies, without a window. The files are real ones.
struct Renaming {
    juce::File song(const juce::String& name) const { return copies.newer.getChildFile(name + ".rib"); }
    HomeThen thenAt(const juce::File& file, const juce::File& home) const
    {
        return homeNow(realDisk(), pathTo(home), pathTo(file));
    }
    void wait()
    {
        while (spare->isWorking())
            deliverMessages();
    }
    SaveEnd save(const juce::File& file, const juce::String& contents)
    {
        SaveEnd end;
        end.saved = true;
        end.file = pathTo(file);
        if (Checksum last; realDisk().checksum(end.file, last) == DiskResult::done)
            end.replaced = last;
        DeskRig::putOnDisk(file, contents);
        end.content = checksumOf(contents.toStdString());
        end.home = thenAt(file, copies.newer);
        return end;
    }
    RenameEnd rename(const juce::File& from, const juce::File& to, const juce::File& newHome)
    {
        RenameEnd end;
        end.before = pathTo(from);
        end.homeBefore = thenAt(from, copies.newer);
        Checksum content;
        REQUIRE(realDisk().checksum(end.before, content) == DiskResult::done);
        end.content = content;
        REQUIRE(to.getParentDirectory().createDirectory());
        end.renamed = realDisk().rename(end.before, pathTo(to)) == DiskResult::done;
        REQUIRE(end.renamed);
        end.file = pathTo(to);
        end.home = thenAt(to, newHome);
        return end;
    }
    RenameEnd rename(const juce::File& from, const juce::File& to) { return rename(from, to, copies.newer); }
    // The names of the copies that are not put aside.
    juce::StringArray namesOfCopies() const
    {
        juce::StringArray names;
        const auto kept = copies.in(copies.newer).spareSongs.getChildFile("kept");
        for (const auto& file : kept.findChildFiles(juce::File::findFiles, true, "*.rib"))
            names.add(file.getFileNameWithoutExtension() + ": " + file.loadFileAsString());
        names.sort(false);
        return names;
    }

    TwoCopies copies;
    std::unique_ptr<SpareSongs> spare = std::make_unique<SpareSongs>(copies.in(copies.newer));
};
} // namespace

TEST_CASE("spare songs: the copy of a song that was renamed in the app gets its new name, too")
{
    Renaming rig;
    const auto song = rig.song("Songs/Bus");
    rig.spare->saved(rig.save(song, "bus"));
    rig.wait();
    REQUIRE(rig.namesOfCopies() == juce::StringArray{"Bus: bus"});
    auto newFile = rig.song("Songs/Late bus");
    juce::StringArray expected{"Late bus: bus with a roof"};
    SUBCASE("another name")
    {
        const auto save = rig.save(song, "bus with a roof");
        rig.spare->renamed(rig.rename(song, newFile), save);
    }
    SUBCASE("only other capitals")
    {
        newFile = rig.song("Songs/BUS");
        expected = {"BUS: bus with a roof"};
        const auto save = rig.save(song, "bus with a roof");
        rig.spare->renamed(rig.rename(song, newFile), save);
    }
    SUBCASE("only other capitals, and nothing else is new")
    {
        newFile = rig.song("Songs/BUS");
        expected = {"BUS: bus"};
        rig.spare->renamed(rig.rename(song, newFile));
    }
    SUBCASE("another folder, without a save")
    {
        newFile = rig.song("Songs/Band/Bus");
        expected = {"Bus: bus"};
        rig.spare->renamed(rig.rename(song, newFile));
    }
    SUBCASE("the save has made a copy of a song with 8 tracks")
    {
        auto save = rig.save(song, "bus with a roof");
        const auto oldSong = rig.song("Songs/Bus (8 tracks)");
        DeskRig::putOnDisk(oldSong, "bus");
        save.oldSong = pathTo(oldSong);
        expected = {"Bus (8 tracks): bus", "Late bus: bus with a roof"};
        rig.spare->renamed(rig.rename(song, newFile), save);
    }
    SUBCASE("another copy of the app is at work, and the song is saved again before that one is done")
    {
        std::unique_ptr<FolderLock> anotherApp;
        const auto folder = rig.copies.in(rig.copies.newer).spareSongs;
        REQUIRE(realDisk().lock(pathTo(folder) / "lock", anotherApp) == DiskResult::done);
        const auto save = rig.save(song, "bus with a roof");
        rig.spare->renamed(rig.rename(song, newFile), save);
        rig.wait();
        REQUIRE(rig.namesOfCopies() == juce::StringArray{"Bus: bus"});
        anotherApp.reset();
        rig.spare->saved(rig.save(newFile, "bus with a door"));
        expected = {"Late bus: bus with a door"};
    }
    SUBCASE("another copy of the app is at work, and a song that is gone by now had the new name")
    {
        std::unique_ptr<FolderLock> anotherApp;
        const auto folder = rig.copies.in(rig.copies.newer).spareSongs;
        REQUIRE(realDisk().lock(pathTo(folder) / "lock", anotherApp) == DiskResult::done);
        rig.spare->saved(rig.save(newFile, "tram"));
        rig.wait();
        REQUIRE(newFile.deleteFile());
        const auto save = rig.save(song, "bus with a roof");
        rig.spare->renamed(rig.rename(song, newFile), save);
        rig.wait();
        anotherApp.reset();
        rig.spare->tryAgain();
    }
    rig.wait();
    CHECK(rig.namesOfCopies() == expected);
    CHECK(rig.copies.songsPutAside().isEmpty());
    rig.spare.reset();
    const Started next{rig.copies};
    CHECK(next.asked().isEmpty());
    CHECK(rig.namesOfCopies() == expected);
}

TEST_CASE("spare songs: a song is renamed twice while another copy of the app is at work, and nobody is asked about it")
{
    Renaming rig;
    auto song = rig.song("Songs/Bus");
    rig.spare->saved(rig.save(song, "bus"));
    rig.wait();
    std::unique_ptr<FolderLock> anotherApp;
    REQUIRE(realDisk().lock(pathTo(rig.copies.in(rig.copies.newer).spareSongs) / "lock", anotherApp) ==
            DiskResult::done);
    for (const auto* name : {"Songs/Late bus", "Songs/Last bus"}) {
        const auto save = rig.save(song, name);
        rig.spare->renamed(rig.rename(song, rig.song(name)), save);
        rig.wait();
        song = rig.song(name);
    }
    rig.spare->tryAgain(); // In vain.
    rig.wait();
    anotherApp.reset();
    rig.spare->tryAgain();
    rig.wait();
    CHECK(rig.namesOfCopies() == juce::StringArray{"Last bus: Songs/Last bus"});
    rig.spare.reset();
    CHECK(Started{rig.copies}.asked().isEmpty());
}

TEST_CASE("spare songs: a song that has left the app's folder under another name counts as deleted there")
{
    Renaming rig;
    const auto song = rig.song("Songs/Bus");
    rig.spare->saved(rig.save(song, "bus"));
    rig.wait();
    const auto end = rig.rename(song, rig.copies.disk.folder.getChildFile("Elsewhere/Bus.rib"), {});
    rig.spare->renamed(end);
    rig.wait();
    CHECK(rig.namesOfCopies().isEmpty());
    CHECK(rig.copies.songsPutAside() == juce::StringArray{"bus"});
    rig.spare.reset();
    CHECK(Started{rig.copies}.asked().isEmpty());
}

TEST_CASE("spare songs: a song moves into the folder of another copy of the app, and its copy is kept there")
{
    Renaming rig;
    rig.copies.saveInOlder("Tram", "tram");
    const auto song = rig.song("Songs/Bus");
    rig.spare->saved(rig.save(song, "bus"));
    rig.wait();
    const auto newFile = rig.copies.older.getChildFile("Songs/Bus.rib");
    rig.spare->renamed(rig.rename(song, newFile, rig.copies.older));
    rig.wait();
    CHECK(rig.namesOfCopies() == juce::StringArray{"Bus: bus", "Tram: tram"});
    rig.spare.reset();
    rig.copies.deleteOlder();
    CHECK(Started{rig.copies}.asked() == "Bring back 2 songs?");
}

TEST_CASE("spare songs: a copy cannot be written, and the song is saved all the same, without a word about the copy")
{
    const TwoCopies copies;
    const auto folders = copies.in(copies.newer);
    const auto song = folders.songs.getChildFile("Bus.rib");
    const auto isDone = [](const RealRig& rig) {
        return !rig.desk.hasUnsavedChanges() && !rig.desk.isSaving() && !rig.desk.isLookingAtDisk();
    };
    juce::StringArray states;
    std::atomic<int> tries = 0;
    {
        RealRig rig{folders};
        const auto start = juce::Time::getMillisecondCounter();
        rig.saveIn(song);
        REQUIRE(rig.waitUntil([&] { return isDone(rig); }));
        states.add(song.loadFileAsString());
        REQUIRE(copies.kept() == states);

        rig.spareDisk.beforeMakeFile = [&](const auto&) { ++tries; };
        SUBCASE("the disk is full")
        {
            rig.spareDisk.insteadOfMakeFile = [](const auto&) { return DiskResult::full; };
        }
        SUBCASE("the disk gets full while the app writes the copy")
        {
            rig.spareDisk.writesUntilFull = 0;
        }
        SUBCASE("nobody may write there")
        {
            rig.spareDisk.insteadOfMakeFile = [](const auto&) { return DiskResult::notAllowed; };
        }
        rig.edit(99);
        rig.desk.save();
        REQUIRE_MESSAGE(
            rig.waitUntil([&] { return isDone(rig) && tries > 0; }), "unsaved changes: ", rig.desk.hasUnsavedChanges(),
            "; save running: ", rig.desk.isSaving(), "; disk work: ", diskWorkOf(rig.desk),
            "; tries to write the copy: ", tries.load(), "; spare copies put off: ", putOffBy(rig.desk),
            "; estimated time to the next round of tries: ", millisecondsToNextTry(start),
            " ms; open question: ", rig.desk.question() != nullptr ? rig.desk.question()->title : juce::String{"none"});
        CHECK(rig.desk.question() == nullptr);
        CHECK(copies.kept() == states); // The last copy is still there.
        states.add(song.loadFileAsString());
        CHECK(states[0] != states[1]);
    }
    RealRig rig{folders}; // There is room again at the next start.
    states.sort(false);
    CHECK(rig.waitUntil([&] { return isDone(rig) && copies.kept() == states; }));
    CHECK(rig.desk.question() == nullptr);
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
    constexpr int songs = 100;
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
        spare.lookForSongsElsewhere();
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
        rig.desk.newSong();
        rig.settle();
        std::unique_ptr<FolderLock> anotherApp;
        REQUIRE(realDisk().lock(pathTo(copies.in(copies.newer).spareSongs) / "lock", anotherApp) == DiskResult::done);
        rig.askToDelete(rig.song("Bus"));
        rig.answer("Delete");
        CHECK(copies.songsPutAside().isEmpty());
    }
    CHECK(copies.songsPutAside() == juce::StringArray{"bus"});
    CHECK(Started{copies}.asked().isEmpty());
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

TEST_CASE("spare songs: the app cannot write beside itself, and another one is at work: it asks when that one is done")
{
    TwoCopies copies;
    copies.saveInOlder("Bus", "bus");
    copies.deleteOlder();
    AppFolders folders = copies.in(copies.newer);
    folders.homeTakesFiles = false;
    std::unique_ptr<FolderLock> anotherApp;
    REQUIRE(realDisk().lock(pathTo(folders.spareSongs) / "lock", anotherApp) == DiskResult::done);
    SpareSongs spare{folders};
    const auto wait = [&] {
        while (spare.isWorking())
            deliverMessages();
    };
    juce::StringArray asked;
    spare.ask = [&](const Question& question, const auto&) { asked.add(question.title); };
    spare.start();
    spare.lookForSongsElsewhere();
    wait();
    CHECK(asked.isEmpty());
    spare.tryAgain(); // The other one is still at work.
    wait();
    CHECK(asked.isEmpty());
    anotherApp.reset();
    spare.tryAgain();
    wait();
    CHECK(asked == juce::StringArray{askedForBus});
}

TEST_CASE(
    "spare songs: under the account of another person, nobody is asked about its copies, and none of them changes")
{
    TwoCopies copies;
    copies.saveInOlder("Bus", "bus");
    copies.deleteOlder();
    copies.saveInNewer("Tram", "tram");
    PlaceOfApp place;
    place.isOnWindows = true;
    place.app = pathTo(copies.newer);
    place.documents = pathTo(copies.in(copies.newer).homeInDocuments);
    place.isOtherAdministrator = [] { return true; };
    DiskWithOthers disk;
    SUBCASE("new songs go beside the app") {}
    SUBCASE("new songs go into the Documents of that person")
    {
        disk.insteadOfMakeFile = [](const std::filesystem::path&) { return DiskResult::notAllowed; };
    }
    AppFolders folders = AppFolders::forApp(disk, place);
    REQUIRE(folders.home == copies.newer);
    REQUIRE(folders.homeTakesFiles == !disk.insteadOfMakeFile);
    const AppFolders ofTest = copies.in(copies.newer); // And not those of whoever runs the tests.
    folders.recovery = ofTest.recovery;
    folders.saves = ofTest.saves;
    folders.usedHomes = ofTest.usedHomes;
    folders.spareSongs = ofTest.spareSongs;
    const auto before = namesAndContentsIn(folders.spareSongs);
    REQUIRE(copies.kept() == juce::StringArray{"bus", "tram"});
    {
        Started rig{copies, folders};
        while (rig.desk.question() != nullptr) { // The app says under which account it runs.
            CHECK_FALSE(rig.asked().startsWith("Bring back"));
            rig.answer(rig.desk.question()->answers.front().label);
        }
        DeskRig::putOnDisk(rig.song("Tram"), "tram with a bell");
        rig.saveOpenSongAs("Tram");
        rig.settle();
        CHECK(rig.asked().isEmpty());
    }
    CHECK(namesAndContentsIn(folders.spareSongs) == before);
    Started usual{copies}; // Under the account of the copies.
    CHECK(usual.asked() == askedForBus);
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

TEST_CASE("spare songs: two songs are renamed while another copy of the app is at work, and no name is lost")
{
    Renaming rig;
    for (const auto* name : {"Bus", "Tram"})
        rig.spare->saved(rig.save(rig.song(juce::String("Songs/") + name), name));
    rig.wait();
    std::unique_ptr<FolderLock> anotherApp;
    REQUIRE(realDisk().lock(pathTo(rig.copies.in(rig.copies.newer).spareSongs) / "lock", anotherApp) ==
            DiskResult::done);
    for (const auto* name : {"Bus", "Tram"}) {
        const auto song = rig.song(juce::String("Songs/") + name);
        const auto save = rig.save(song, juce::String(name) + " with a roof");
        rig.spare->renamed(rig.rename(song, rig.song(juce::String("Songs/Late ") + name)), save);
        rig.wait();
    }
    anotherApp.reset();
    rig.spare->tryAgain();
    rig.wait();
    CHECK(rig.namesOfCopies() == juce::StringArray{"Late Bus: Bus with a roof", "Late Tram: Tram with a roof"});
    CHECK(rig.copies.songsPutAside().isEmpty());
    rig.spare.reset();
    CHECK(Started{rig.copies}.asked().isEmpty());
}


TEST_CASE("spare songs: a song moves into another home folder, and the same song is at the old place again")
{
    Renaming rig;
    rig.copies.saveInOlder("Tram", "tram");
    const auto song = rig.song("Songs/Bus");
    rig.spare->saved(rig.save(song, "bus"));
    rig.wait();
    const auto newFile = rig.copies.older.getChildFile("Songs/Late bus.rib");
    const auto end = rig.rename(song, newFile, rig.copies.older);
    DeskRig::putOnDisk(song, "bus"); // As when a program for backups brings it back.
    rig.spare->renamed(end);
    rig.wait();
    CHECK(rig.namesOfCopies() == juce::StringArray{"Bus: bus", "Late bus: bus", "Tram: tram"});
    REQUIRE(song.deleteFile()); // The person did not want it there.
    for (int round = 0; round < 3; ++round) {
        rig.spare->tryAgain();
        rig.wait();
    }
    CHECK(rig.namesOfCopies().contains("Late bus: bus"));
    rig.spare.reset();
    rig.copies.deleteOlder();
    CHECK(Started{rig.copies}.asked() == "Bring back 2 songs?");
}



TEST_CASE("spare songs: an old name of a finished rename is put aside like any deleted song again")
{
    Renaming rig;
    const auto song = rig.song("Songs/Bus");
    rig.spare->saved(rig.save(song, "bus"));
    rig.wait();
    const auto renamed = rig.song("Songs/Late bus");
    const auto save = rig.save(song, "bus with a roof");
    rig.spare->renamed(rig.rename(song, renamed), save);
    rig.wait();
    REQUIRE(rig.namesOfCopies() == juce::StringArray{"Late bus: bus with a roof"});
    const auto again = rig.song("Songs/Bus");
    rig.spare->saved(rig.save(again, "another bus"));
    rig.spare->saved(rig.save(rig.song("Songs/Tram"), "tram"));
    rig.wait();
    REQUIRE(rig.namesOfCopies() ==
            juce::StringArray{"Bus: another bus", "Late bus: bus with a roof", "Tram: tram"});
    REQUIRE(again.deleteFile());
    rig.spare->saved(rig.save(rig.song("Songs/Tram"), "tram with a bell"));
    rig.wait();
    CHECK(rig.namesOfCopies() == juce::StringArray{"Late bus: bus with a roof", "Tram: tram with a bell"});
    CHECK(rig.copies.songsPutAside() == juce::StringArray{"another bus"});
    rig.spare.reset();
    CHECK(Started{rig.copies}.asked().isEmpty());
}

} // namespace iconsequence::test
