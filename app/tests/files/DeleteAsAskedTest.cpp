#include "TwoCopies.h"
#include "files/FileThen.h"
#include "songfile/storage/LeftCopies.h"
#include "songfile/storage/SaveNote.h"

namespace iconsequence::test {

namespace {
const juce::String spareCopyStays = "RibBit keeps a spare copy in the folder missing.";

std::string markOf(const juce::File& home)
{
    return homeNow(realDisk(), pathTo(home), pathTo(home.getChildFile("Songs/Bus.rib"))).mark;
}

// The app beside its songs, with "Bus" and a spare copy of it.
struct WithBus : Started {
    explicit WithBus(const TwoCopies& copies) : Started(copies), bus(song("Bus"))
    {
        realRecycleBin = [this](const juce::File& file) {
            recycled.push_back(file);
            return file.deleteFile();
        };
        putOnDisk(bus, "bus");
        saveOpenSongAs("Bus");
        settle();
        desk.newSong();
        settle();
    }

    const juce::File bus;
};

// The save that wrote this file was complete, and the app was stopped before it had tidied up.
struct StoppedSave {
    StoppedSave(const TwoCopies& copies, const juce::File& bus)
        : recovery(pathTo(copies.in(copies.newer).recovery)), home(pathTo(copies.newer))
    {
        const auto song = realDisk().resolved(pathTo(bus));
        note.folder = song.parent_path();
        note.name = "Bus.rib";
        note.temporary = "Bus x.saving";
        note.backup = "Bus x backup.rib";
        note.replaced = checksumOf("the bus before");
        note.newestCopy = 1;
        SongFolder stopped{realDisk(), RunFolder::make(realDisk(), recovery), home};
        REQUIRE(stopped.copies.write(1, "bus", {.title = "Bus"}));
        REQUIRE(realDisk().makeFolder(stopped.copies.notes()) == DiskResult::done);
        noteFile = stopped.copies.notes() / "save-1.note";
        REQUIRE(writeNewFile(realDisk(), noteFile, firstLine(note) + checkedLine(checksumOf("bus")) + savedLine()) ==
                DiskResult::done);
        REQUIRE(writeNewFile(realDisk(), note.backupFile(), "the bus before") == DiskResult::done);
    }
    // At the next start.
    std::size_t copiesToAskAbout() const { return findLeftBehind(realDisk(), recovery, home).copies.size(); }
    std::string noteText() const { return juce::File{toText(textOf(noteFile))}.loadFileAsString().toStdString(); }

    const std::filesystem::path recovery;
    const std::filesystem::path home;
    SaveNote note;
    std::filesystem::path noteFile;
};

// Somebody takes the stick of the app out and puts another one in, with equal files and a home folder of its own.
struct SecondStick {
    explicit SecondStick(const TwoCopies& toChange) : copies(toChange) { copies.saveIn(second, "Bus", "bus"); }
    void putIn() const
    {
        REQUIRE(copies.newer.moveFileTo(first));
        REQUIRE(second.moveFileTo(copies.newer));
    }

    const TwoCopies& copies;
    const juce::File first = copies.disk.folder.getChildFile("First stick");
    const juce::File second = copies.disk.folder.getChildFile("Second stick");
};
} // namespace

TEST_CASE("Delete: a spare copy for one version does not promise copies for the others")
{
    TwoCopies copies;
    WithBus rig{copies};
    const auto other = rig.song("Bus v2");
    rig.putOnDisk(other, "bus v2");
    rig.desk.deleteVersions("Bus", {rig.bus, other});
    rig.settle();
    REQUIRE(rig.asked().contains("2 versions"));
    CHECK_FALSE(rig.askedText().contains("spare copies"));
}

TEST_CASE("Delete: the question says when there is a spare copy, and only then")
{
    TwoCopies copies;
    WithBus rig{copies};
    rig.askToDelete(rig.bus);
    CHECK(rig.askedText().endsWith("\n" + spareCopyStays));
    rig.answer("Cancel");

    DeskRig::putOnDisk(rig.bus, "bus from another program");
    rig.askToDelete(rig.bus);
    CHECK_FALSE(rig.askedText().contains("spare copy")); // The one that is kept has something else in it.
    rig.answer("Cancel");
    CHECK(rig.recycled.empty());
}

TEST_CASE("Delete: the folder is the last one that was used then, so a new copy of the app learns there what is gone")
{
    TwoCopies copies;
    WithBus rig{copies};
    copies.saveInOlder("Tram", "tram");
    const auto isLast = [&](const juce::File& home) {
        const auto used = UsedFolders{realDisk(), pathTo(copies.in(home).usedHomes)}.newestFirst();
        REQUIRE(used);
        REQUIRE(!used->empty());
        return used->front().home.folder == pathTo(home);
    };
    REQUIRE(isLast(copies.older));
    rig.askToDelete(rig.bus);
    rig.answer("Delete");
    REQUIRE_FALSE(rig.bus.exists());
    CHECK(isLast(copies.newer));
}

TEST_CASE("Delete: the answer counts only for the song that was there when the app asked")
{
    TwoCopies copies;
    WithBus rig{copies};
    rig.askToDelete(rig.bus);
    REQUIRE(rig.asked().contains("Move"));

    SUBCASE("another program changes the file meanwhile")
    {
        DeskRig::putOnDisk(rig.bus, "bus from another program");
        rig.answer("Delete");
        CHECK(rig.asked() == questions::quoted("Bus.rib") + " was not deleted.");
        CHECK(rig.askedText() == "It has changed since the app asked. The file is still there.");
        CHECK(rig.bus.loadFileAsString() == "bus from another program");
        CHECK(rig.recycled.empty());
        CHECK(copies.songsPutAside().isEmpty());

        rig.answer("OK");
        rig.askToDelete(rig.bus); // Asked again, it is about this one.
        rig.answer("Delete");
        CHECK(rig.asked().isEmpty());
        CHECK_FALSE(rig.bus.exists());
    }
    SUBCASE("another program holds the file for a moment, and changes it before it lets go")
    {
        rig.whileFileIsHeld = [&rig] { DeskRig::putOnDisk(rig.bus, "bus from another program"); };
        rig.answer("Delete");
        CHECK(rig.askedText() == "It has changed since the app asked. The file is still there.");
        CHECK(rig.bus.loadFileAsString() == "bus from another program");
        CHECK(rig.recycled.empty());
    }
    SUBCASE("the same is written again")
    {
        DeskRig::putOnDisk(rig.bus, "bus");
        rig.answer("Delete");
        CHECK(rig.asked().isEmpty());
        CHECK_FALSE(rig.bus.exists());
        CHECK(copies.songsPutAside() == juce::StringArray{"bus"});
    }
    SUBCASE("somebody deletes the file in Explorer first")
    {
        rig.edit(97); // The open song is another one, and it has unsaved work.
        REQUIRE(rig.bus.deleteFile());
        rig.answer("Delete");
        CHECK(rig.asked().isEmpty()); // It is gone, as they wanted.
        CHECK(rig.recycled.empty());
        CHECK(rig.desk.hasUnsavedChanges());
        CHECK(copies.songsPutAside() == juce::StringArray{"bus"});
    }
}

TEST_CASE("Delete: the next start does not bring the song back from a save that was stopped before it had tidied up")
{
    TwoCopies copies;
    WithBus rig{copies};
    const StoppedSave save{copies, rig.bus};
    SUBCASE("deleted in the app")
    {
        rig.askToDelete(rig.bus);
        rig.answer("Delete");
        CHECK(save.copiesToAskAbout() == 0);
        CHECK(realDisk().look(save.note.backupFile()) == Found::nothing);
    }
    SUBCASE("deleted in Explorer: nobody has told the app, so everything that is left of the song stays")
    {
        REQUIRE(rig.bus.deleteFile());
        CHECK(save.copiesToAskAbout() == 1);
        CHECK(realDisk().look(save.note.backupFile()) == Found::file);
    }
    CHECK_FALSE(rig.bus.exists());
}

TEST_CASE("Delete: the song does not go into the Recycle Bin, and then it is lost: its recovery copy is still offered")
{
    TwoCopies copies;
    WithBus rig{copies};
    const StoppedSave save{copies, rig.bus};
    rig.realRecycleBin = [](const juce::File&) { return false; };
    rig.askToDelete(rig.bus);
    rig.answer("Delete");
    CHECK(rig.asked() == questions::quoted("Bus.rib") + " was not deleted.");
    REQUIRE(rig.bus.loadFileAsString() == "bus");
    REQUIRE(rig.bus.deleteFile());
    CHECK(save.copiesToAskAbout() == 1);
}

TEST_CASE("Delete: the question does not promise a spare copy that belongs to the folder this one was copied from")
{
    TwoCopies copies;
    {
        const WithBus first{copies};
    }
    const auto copied = copies.disk.folder.getChildFile("App 3");
    REQUIRE(copies.newer.copyDirectoryTo(copied));
    REQUIRE(markOf(copied) == markOf(copies.newer));
    const auto song = copied.getChildFile("Songs/Bus.rib");
    std::unique_ptr<FolderLock> anotherApp; // So the copied folder cannot get a mark of its own yet.
    REQUIRE(realDisk().lock(pathTo(copies.in(copied).spareSongs) / "lock", anotherApp) == DiskResult::done);
    {
        Started rig{copies, copied};
        REQUIRE(markOf(copied) == markOf(copies.newer));
        rig.askToDelete(song);
        REQUIRE(rig.asked().contains("Move"));
        CHECK_FALSE(rig.askedText().contains("spare copy"));
    }
    anotherApp.reset();
    Started rig{copies, copied};
    CHECK(markOf(copied) != markOf(copies.newer));
    rig.askToDelete(song);
    CHECK(rig.askedText().endsWith("\n" + spareCopyStays)); // Now it has one.
}

TEST_CASE("Delete: nothing goes from another stick that came into the place of the first one meanwhile")
{
    TwoCopies copies;
    WithBus rig{copies};
    const SecondStick stick{copies};
    REQUIRE(markOf(copies.newer) != markOf(stick.second));
    REQUIRE(copies.kept() == juce::StringArray{"bus", "bus"}); // One for each stick.
    rig.askToDelete(rig.bus);
    REQUIRE(rig.asked().contains("Move"));
    stick.putIn();
    bool isThere = true;
    SUBCASE("with an equal song")
    {
        rig.answer("Delete");
        CHECK(rig.askedText() == "It has changed since the app asked. The file is still there.");
    }
    SUBCASE("without the song")
    {
        REQUIRE(rig.bus.deleteFile());
        isThere = false;
        rig.answer("Delete");
        CHECK(rig.askedText() == "It has changed since the app asked.");
    }
    CHECK(rig.asked() == questions::quoted("Bus.rib") + " was not deleted.");
    CHECK(rig.recycled.empty());
    CHECK(rig.bus.exists() == isThere);
    CHECK(stick.first.getChildFile("Songs/Bus.rib").exists());
    CHECK(copies.songsPutAside().isEmpty());
}

TEST_CASE("Delete: when the folder of the app goes away, the app says so, and not that a song has changed")
{
    TwoCopies copies;
    WithBus rig{copies};
    const auto away = copies.disk.folder.getChildFile("Away");
    SUBCASE("a song")
    {
        rig.askToDelete(rig.bus);
        REQUIRE(rig.asked().contains("Move"));
        REQUIRE(copies.newer.moveFileTo(away));
        rig.answer("Delete");
        CHECK(rig.asked() == questions::quoted("Bus.rib") + " was not deleted.");
        CHECK(rig.askedText() == "Its folder or drive is not there any more.");
        CHECK(rig.recycled.empty());
        CHECK(away.getChildFile("Songs/Bus.rib").exists());
    }
    SUBCASE("several versions, after the first one")
    {
        const auto second = rig.bus.getSiblingFile("Bus v2.rib");
        const auto third = rig.bus.getSiblingFile("Bus v3.rib");
        DeskRig::putOnDisk(second, "second");
        DeskRig::putOnDisk(third, "third");
        rig.realRecycleBin = [&](const juce::File& file) {
            rig.recycled.push_back(file);
            const auto isGone = file.deleteFile();
            if (file == rig.bus)
                juce::ignoreUnused(copies.newer.moveFileTo(away));
            return isGone;
        };
        rig.desk.deleteVersions("Bus", {rig.bus, second, third});
        rig.settle();
        rig.answer("Delete");
        REQUIRE(away.isDirectory());
        CHECK(rig.asked().startsWith("1 of 3 versions are in the "));
        const juce::String why = "The folder cannot be found. Its drive may have been taken out.";
        CHECK(rig.desk.question()->lines == juce::StringArray{"Bus v2.rib: " + why, "Bus v3.rib: " + why});
        REQUIRE(away.moveFileTo(copies.newer));
        rig.answer("Try again");
        CHECK(rig.asked().isEmpty());
        CHECK(rig.recycled == std::vector{rig.bus, second, third});
        CHECK_FALSE(third.exists());
    }
}

TEST_CASE("Delete: when the copies cannot be reached just now, only the copy of the deleted song goes later")
{
    TwoCopies copies;
    const auto locked = pathTo(copies.in(copies.newer).spareSongs) / "lock";
    std::unique_ptr<FolderLock> anotherApp;
    SUBCASE("a song")
    {
        {
            WithBus rig{copies};
            const SecondStick stick{copies};
            REQUIRE(realDisk().lock(locked, anotherApp) == DiskResult::done);
            rig.askToDelete(rig.bus);
            rig.answer("Delete");
            REQUIRE_FALSE(rig.bus.exists());
            stick.putIn();
            anotherApp.reset();
        }
        CHECK(copies.kept() == juce::StringArray{"bus", "bus"});
        CHECK(copies.songsPutAside().isEmpty()); // Nobody deleted anything on the stick that is in now.
    }
    SUBCASE("an own sound")
    {
        const SecondStick stick{copies};
        {
            Started other{copies, stick.second};
            other.saveSound("Bass");
        }
        {
            Started rig{copies};
            rig.answer("OK"); // The song and the sound have come from there.
            REQUIRE(copies.keptSounds() == juce::StringArray{"Bass", "Bass"});
            REQUIRE(realDisk().lock(locked, anotherApp) == DiskResult::done);
            REQUIRE(rig.app.ownPresets.remove({"Bass"}));
            rig.settle();
            REQUIRE_FALSE(copies.newer.getChildFile("Sounds/Bass.bit").exists());
            stick.putIn();
            anotherApp.reset();
        }
        CHECK(copies.keptSounds() == juce::StringArray{"Bass", "Bass"});
        CHECK(copies.soundsPutAside().isEmpty());
    }
}

TEST_CASE("Delete: an own sound of another stick stays, and the app says why")
{
    TwoCopies copies;
    const SecondStick stick{copies};
    {
        Started other{copies, stick.second};
        other.saveSound("Bass");
    }
    Started rig{copies};
    rig.answer("OK"); // The song and the sound have come from there.
    REQUIRE(rig.sounds() == "Bass");
    stick.putIn();
    REQUIRE(rig.app.ownPresets.remove({"Bass"}));
    rig.settle();
    CHECK(rig.asked() == "The sound " + nameWithFolder({"Bass"}) + " was not deleted.");
    CHECK(rig.askedText() == "It has changed since the app asked. The file is still there.");
    CHECK(copies.newer.getChildFile("Sounds/Bass.bit").exists());
    CHECK(stick.first.getChildFile("Sounds/Bass.bit").exists());
    CHECK(copies.soundsPutAside().isEmpty());
}

TEST_CASE("Delete: a song that is only in the cloud is known by its size and date, and nobody fetches it")
{
    TemporaryFolder folder;
    const auto bus = folder.folder.getChildFile("Bus.rib");
    DeskRig::putOnDisk(bus, "bus");
    DiskWithOthers disk;
    disk.isInCloud = [](const std::filesystem::path&) { return true; };
    int reads = 0;
    disk.beforeRead = disk.beforeChecksum = [&](const std::filesystem::path&) {
        ++reads;
        return std::nullopt;
    };
    const auto then = fileNow(disk, {}, pathTo(bus));
    CHECK_FALSE(then.content);
    CHECK(isItStillThere(disk, pathTo(bus), then) == IsItStillThere::yes);
    const auto date = bus.getLastModificationTime();
    SUBCASE("another size")
    {
        DeskRig::putOnDisk(bus, "bus with a roof");
        REQUIRE(bus.setLastModificationTime(date));
        CHECK(isItStillThere(disk, pathTo(bus), then) == IsItStillThere::anotherOne);
    }
    SUBCASE("another date")
    {
        REQUIRE(bus.setLastModificationTime(date + juce::RelativeTime::minutes(1)));
        CHECK(isItStillThere(disk, pathTo(bus), then) == IsItStillThere::anotherOne);
    }
    SUBCASE("gone")
    {
        REQUIRE(bus.deleteFile());
        CHECK(isItStillThere(disk, pathTo(bus), then) == IsItStillThere::gone);
    }
    CHECK(reads == 0);
}

TEST_CASE("Delete: the question about the open song through another name moves nothing and changes no note")
{
    TwoCopies copies;
    WithBus rig{copies};
    rig.desk.open(rig.bus);
    rig.settle();
    REQUIRE(pathTo(rig.desk.file()) == pathTo(rig.bus));

    auto alias = rig.bus.getSiblingFile("Alias.rib");
    if (!rig.bus.createSymbolicLink(alias, false)) {
        alias = rig.bus.getSiblingFile("bus.rib"); // Other capitals, where the drive does not care about them.
        if (realDisk().look(pathTo(alias)) != Found::file ||
            realDisk().isSameFile(pathTo(alias), pathTo(rig.bus)) != true) {
            MESSAGE("Not tested, because this computer does not let the file have another name");
            return;
        }
    }
    const StoppedSave save{copies, rig.bus};
    const auto noteBefore = save.noteText();
    const auto keptBefore = copies.kept();
    const auto putBefore = copies.songsPutAside();

    rig.askToDelete(alias);
    REQUIRE(rig.asked().contains("Move"));
    rig.answer("Delete");
    CHECK(rig.asked() == questions::couldNotDelete(alias.getFileName()).title);
    CHECK(rig.recycled.empty());
    CHECK(rig.bus.existsAsFile());
    CHECK(realDisk().look(pathTo(alias)) == Found::file);
    CHECK(save.noteText() == noteBefore);
    CHECK(realDisk().look(save.note.backupFile()) == Found::file);
    CHECK(copies.kept() == keptBefore);
    CHECK(copies.songsPutAside() == putBefore);
    rig.answer("OK");
}

#if JUCE_MAC
TEST_CASE("Delete: nobody can read the song or its date: it stays, and the app does not say that it has changed")
{
    using std::filesystem::perms;
    TwoCopies copies;
    WithBus rig{copies};
    const auto songs = pathTo(rig.bus.getParentDirectory());
    std::filesystem::permissions(pathTo(rig.bus), perms::none);
    std::filesystem::permissions(songs, perms::owner_write | perms::owner_exec);
    rig.askToDelete(rig.bus);
    rig.answer("Delete");
    std::filesystem::permissions(songs, perms::owner_all);
    std::filesystem::permissions(pathTo(rig.bus), perms::owner_all);
    CHECK(rig.asked() == questions::quoted("Bus.rib") + " was not deleted.");
    CHECK_FALSE(rig.askedText().contains("changed"));
    CHECK(rig.recycled.empty());
    CHECK(rig.bus.loadFileAsString() == "bus");
}
#endif

TEST_CASE("Delete: a song that nobody can read, neither at the question nor at the answer, stays")
{
    TemporaryFolder folder;
    const auto bus = folder.folder.getChildFile("Bus.rib");
    DeskRig::putOnDisk(bus, "bus");
    DiskWithOthers disk;
    disk.beforeChecksum = [](const std::filesystem::path&) { return DiskResult::inUse; };
    const auto noDate = [](const std::filesystem::path&) { return DiskResult::notAllowed; };
    const auto date = bus.getLastModificationTime();
    SUBCASE("its size and date are known both times")
    {
        CHECK(isItStillThere(disk, pathTo(bus), fileNow(disk, {}, pathTo(bus))) == IsItStillThere::yes);
    }
    SUBCASE("without a date, another one of the same size can be there")
    {
        disk.insteadOfList = noDate;
        const auto then = fileNow(disk, {}, pathTo(bus));
        DeskRig::putOnDisk(bus, "car");
        CHECK(isItStillThere(disk, pathTo(bus), then) == IsItStillThere::nobodyKnows);
        disk.insteadOfList = {};
        CHECK(isItStillThere(disk, pathTo(bus), then) == IsItStillThere::nobodyKnows);
    }
    SUBCASE("the content is known only once")
    {
        const auto then = fileNow(disk, {}, pathTo(bus));
        disk.beforeChecksum = {};
        DeskRig::putOnDisk(bus, "car");
        REQUIRE(bus.setLastModificationTime(date));
        CHECK(isItStillThere(disk, pathTo(bus), then) == IsItStillThere::nobodyKnows);
    }
}

} // namespace iconsequence::test
