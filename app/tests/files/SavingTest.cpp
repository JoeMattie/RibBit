#include "DeskRig.h"
#include "files/Paths.h"

using namespace iconsequence;
using test::DeskRig;

namespace {
const Song& savedSong(const DeskRig& rig, const juce::File& file)
{
    const auto found = rig.keeper->files.find(pathTo(file));
    REQUIRE(found != rig.keeper->files.end());
    return found->second.song;
}
} // namespace

TEST_CASE("the first Save asks for a name and place, and suggests the title")
{
    DeskRig rig;
    REQUIRE(rig.app.workspace.change(renameSong("Night bus")));
    rig.desk.save();
    rig.settle();
    REQUIRE(rig.windows->isOpen());
    CHECK(rig.windows->startedAt == rig.song("Night bus"));
    CHECK(rig.folders.songs.isDirectory()); // Made now, because it is needed now.

    SUBCASE("a name")
    {
        rig.windows->choose(rig.song("Other name"));
        rig.settle();
        CHECK(rig.desk.file() == rig.song("Other name"));
        CHECK_FALSE(rig.desk.hasUnsavedChanges());
        CHECK(savedSong(rig, rig.song("Other name")).name == "Night bus"); // Title and file name are two things.
        CHECK(rig.ear.message == "Saved Other name.iconseq.");
    }
    SUBCASE("cancel")
    {
        rig.windows->cancel();
        rig.settle();
        CHECK(rig.desk.file() == juce::File{});
        CHECK(rig.desk.hasUnsavedChanges());
        CHECK(rig.keeper->allSaves.empty());
    }
}

TEST_CASE("the suggested name is one that a file can have, and is free")
{
    DeskRig rig;
    REQUIRE(rig.folders.songs.createDirectory().wasOk());
    REQUIRE(rig.song("Bus").create().wasOk());
    REQUIRE(rig.app.workspace.change(renameSong("Bus")));
    rig.desk.save();
    rig.settle();
    CHECK(rig.windows->startedAt.getFileName() == "Bus 2.iconseq");
    rig.windows->cancel();

    REQUIRE(rig.song("Bus 2").create().wasOk());
    REQUIRE(rig.app.workspace.change(renameSong("Bus 2")));
    rig.desk.save();
    rig.settle();
    CHECK(rig.windows->startedAt.getFileName() == "Bus 3.iconseq");
    rig.windows->cancel();

    REQUIRE(rig.app.workspace.change(renameSong("a/b: c?")));
    rig.desk.save();
    rig.settle();
    CHECK(rig.windows->startedAt.getParentDirectory() == rig.folders.songs);
    CHECK_FALSE(rig.windows->startedAt.getFileName().containsAnyOf("/:?"));
    rig.windows->cancel();

    REQUIRE(rig.app.workspace.change(renameSong("")));
    rig.desk.save();
    rig.settle();
    CHECK(rig.windows->startedAt.getFileName() == "Untitled song.iconseq");
}

TEST_CASE("after that, Save writes over the same file without asking")
{
    DeskRig rig;
    rig.saveOpenSongAs("Bus");
    rig.edit(133);
    CHECK(rig.desk.hasUnsavedChanges());
    rig.desk.save();
    rig.settle();
    CHECK_FALSE(rig.windows->isOpen());
    CHECK(rig.desk.question() == nullptr);
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    REQUIRE(rig.keeper->allSaves.size() == 1);
    CHECK_FALSE(rig.keeper->allSaves[0].agreed);
    CHECK(savedSong(rig, rig.song("Bus")).tempo == Tempo{133});
}

TEST_CASE("Save as asks for a new name, and work goes on in the new file")
{
    DeskRig rig;
    rig.saveOpenSongAs("Bus");
    REQUIRE(rig.folders.songs.createDirectory().wasOk());
    REQUIRE(rig.song("Bus").create().wasOk());
    rig.edit();
    rig.desk.saveAs();
    rig.settle();
    CHECK(rig.windows->startedAt.getFileName() == "Bus 2.iconseq");
    rig.windows->choose(rig.song("Tram"));
    rig.settle();
    CHECK(rig.desk.file() == rig.song("Tram"));
    CHECK(savedSong(rig, rig.song("Bus")).tempo == Tempo{120});

    rig.edit(200);
    rig.desk.save();
    rig.settle();
    CHECK(savedSong(rig, rig.song("Tram")).tempo == Tempo{200});
    CHECK(savedSong(rig, rig.song("Bus")).tempo == Tempo{120});
}

TEST_CASE("Export project file writes a copy, and nothing changes for the open "
          "song")
{
    DeskRig rig;
    rig.saveOpenSongAs("Bus");
    rig.edit(133);
    rig.desk.exportProjectFile();
    rig.settle();
    REQUIRE(rig.windows->isOpen());
    CHECK(rig.windows->startedAt.getParentDirectory() == rig.folders.exports);
    const auto copy = rig.folders.exports.getChildFile("For the band.iconseq");
    rig.windows->choose(copy);
    rig.settle();
    CHECK(savedSong(rig, copy).tempo == Tempo{133});
    CHECK(rig.desk.file() == rig.song("Bus"));
    CHECK(rig.desk.hasUnsavedChanges());
    CHECK(rig.ear.message == "Exported For the band.iconseq.");
}

TEST_CASE("the last folder is remembered for each kind of file, also for the "
          "next start")
{
    auto settings = std::make_unique<juce::PropertySet>();
    auto& remembered = *settings;
    DeskRig rig{std::move(settings)};
    const auto stick = rig.disk.folder.getChildFile("Stick");
    const auto mail = rig.disk.folder.getChildFile("Mail");
    REQUIRE(stick.createDirectory().wasOk());
    REQUIRE(mail.createDirectory().wasOk());

    rig.desk.saveAs();
    rig.settle();
    rig.windows->choose(stick.getChildFile("A.iconseq"));
    rig.settle();
    rig.desk.exportProjectFile();
    rig.settle();
    CHECK(rig.windows->startedAt.getParentDirectory() == rig.folders.exports);
    rig.windows->choose(mail.getChildFile("B.iconseq"));
    rig.settle();

    DeskRig next{std::make_unique<juce::PropertySet>(remembered)};
    next.desk.save();
    next.settle();
    CHECK(next.windows->startedAt.getParentDirectory() == stick);
    next.windows->cancel();
    next.desk.exportProjectFile();
    next.settle();
    CHECK(next.windows->startedAt.getParentDirectory() == mail);
    next.windows->cancel();

    SUBCASE("and when it is gone, the usual one takes its place")
    {
        REQUIRE(stick.deleteRecursively());
        next.desk.save();
        next.settle();
        CHECK(next.windows->startedAt.getParentDirectory() == next.folders.songs);
    }
}

TEST_CASE("the dot comes with a change and goes with undo")
{
    DeskRig rig;
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    SUBCASE("tempo")
    {
        rig.edit();
    }
    SUBCASE("title")
    {
        REQUIRE(rig.app.workspace.change(renameSong("X")));
    }
    SUBCASE("author")
    {
        REQUIRE(rig.app.workspace.change(setAuthor("X")));
    }
    SUBCASE("comment")
    {
        REQUIRE(rig.app.workspace.change(setComment("X")));
    }
    CHECK(rig.desk.hasUnsavedChanges());
    rig.app.workspace.undo();
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
}

TEST_CASE("moving the cursor, playing and settings of the app are no changes "
          "to the song")
{
    DeskRig rig;
    rig.app.workspace.tapSlot({3, 7});
    rig.app.workspace.togglePlay();
    rig.app.workspace.setLooping(true);
    rig.app.settings.setValue("anything", 1);
    rig.settle();
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
}

TEST_CASE("saving leaves playback alone")
{
    DeskRig rig;
    rig.app.workspace.togglePlay();
    REQUIRE(rig.app.workspace.isPlaying());
    rig.saveOpenSongAs("Bus");
    CHECK(rig.app.workspace.isPlaying());
}

TEST_CASE("an edit while a save runs is kept, and the dot stays for it")
{
    DeskRig rig;
    rig.saveOpenSongAs("Bus");
    rig.edit(133);
    rig.keeper->holdsSavesBack = true;
    rig.desk.save();
    rig.settle();
    CHECK(rig.desk.isSaving());
    CHECK(rig.desk.hasUnsavedChanges());

    rig.edit(150);
    CHECK(rig.app.editor.song().tempo == Tempo{150});
    rig.keeper->endSaveWell();
    rig.settle();
    CHECK(savedSong(rig, rig.song("Bus")).tempo == Tempo{133});
    CHECK(rig.desk.hasUnsavedChanges());

    rig.desk.save(); // A second Save is never ignored, however quickly it comes.
    rig.edit(160);
    rig.desk.save();
    rig.keeper->endSaveWell();
    rig.keeper->endSaveWell();
    rig.settle();
    CHECK(savedSong(rig, rig.song("Bus")).tempo == Tempo{160});
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
}

TEST_CASE("a file that changed on disk is replaced only when the person says so")
{
    DeskRig rig;
    rig.saveOpenSongAs("Bus");
    rig.edit(133);
    const auto somebodyElses = DeskRig::putOnDisk(rig.song("Bus"), "Somebody else's work");
    rig.keeper->nextTroubles = {SaveTrouble::nameIsTaken};
    rig.desk.save();
    rig.settle();
    CHECK_FALSE(rig.keeper->allSaves.back().agreed); // Not before they were asked.
    CHECK(rig.asked().contains("was changed somewhere else"));
    CHECK(rig.desk.hasUnsavedChanges());

    SUBCASE("Replace")
    {
        SUBCASE("at once") {}
        SUBCASE("after the file has changed once more, which nobody agreed to replace")
        {
            DeskRig::putOnDisk(rig.song("Bus"), "Even newer work");
        }
        rig.answer("Replace");
        CHECK(rig.keeper->allSaves.back().agreed == somebodyElses);
        CHECK(savedSong(rig, rig.song("Bus")).tempo == Tempo{133});
        CHECK_FALSE(rig.desk.hasUnsavedChanges());
    }
    SUBCASE("Save as")
    {
        rig.answer("Save as");
        rig.windows->choose(rig.song("Tram"));
        rig.settle();
        CHECK(rig.desk.file() == rig.song("Tram"));
        CHECK(savedSong(rig, rig.song("Bus")).tempo == Tempo{120});
    }
    SUBCASE("Cancel")
    {
        rig.answer("Cancel");
        CHECK(rig.keeper->allSaves.size() == 1);
        CHECK(rig.desk.hasUnsavedChanges());
    }
    CHECK(rig.desk.question() == nullptr);
}

TEST_CASE("a name that exists is replaced after the system has asked, or else "
          "after we have")
{
    DeskRig rig;
    const auto old = DeskRig::putOnDisk(rig.song("Bus"), "An older song");
    rig.desk.saveAs();
    rig.settle();

    SUBCASE("the system asked")
    {
        rig.windows->choose(rig.song("Bus"), true);
        rig.settle();
        CHECK(rig.keeper->allSaves.back().agreed == old);
        CHECK(rig.desk.question() == nullptr);
    }
    SUBCASE("it asked about the name without the ending")
    {
        rig.keeper->nextTroubles = {SaveTrouble::nameIsTaken};
        rig.windows->choose(rig.song("Bus"), false);
        rig.settle();
        CHECK_FALSE(rig.keeper->allSaves.back().agreed);
        CHECK(rig.asked().contains("There already is a file"));
        SUBCASE("Replace")
        {
            rig.answer("Replace");
            CHECK(rig.keeper->allSaves.back().agreed == old);
            CHECK(rig.desk.file() == rig.song("Bus"));
        }
        SUBCASE("Other name")
        {
            rig.answer("Other name");
            CHECK(rig.windows->isOpen());
        }
        SUBCASE("Cancel")
        {
            rig.answer("Cancel");
            CHECK(rig.desk.file() == juce::File{});
        }
    }
}

TEST_CASE("with a read-only file, Save becomes Save as")
{
    DeskRig rig;
    rig.saveOpenSongAs("Bus");
    rig.edit();
    rig.keeper->nextTroubles = {SaveTrouble::mayNotBeChanged};
    rig.desk.save();
    rig.settle();
    CHECK(rig.asked().contains("is read-only"));
    SUBCASE("Save as")
    {
        rig.answer("Save as");
        rig.windows->choose(rig.song("Tram"));
        rig.settle();
        CHECK(rig.desk.file() == rig.song("Tram"));
        CHECK_FALSE(rig.desk.hasUnsavedChanges());
    }
    SUBCASE("Cancel")
    {
        rig.answer("Cancel");
        CHECK(rig.desk.hasUnsavedChanges());
        CHECK(rig.desk.file() == rig.song("Bus"));
    }
}

TEST_CASE("a drive that is not safe is refused, and another place is asked for")
{
    DeskRig rig;
    rig.keeper->nextTroubles = {SaveTrouble::driveIsNotSafe};
    const auto isExport = [] {
        bool exports = false;
        SUBCASE("an export")
        {
            exports = true;
        }
        SUBCASE("a save") {}
        return exports;
    }();
    isExport ? rig.desk.exportProjectFile() : rig.desk.saveAs();
    rig.settle();
    rig.windows->choose(rig.disk.folder.getChildFile("Stick/Bus.iconseq"));
    rig.settle();
    CHECK(rig.asked() == "Nothing was saved.");
    CHECK(rig.askedText() == "Because."); // The keeper's own words.
    rig.answer("Other place");
    REQUIRE(rig.windows->isOpen());
    CHECK(rig.windows->heading.contains(isExport ? "Export" : "Save"));
    rig.windows->choose(rig.song("Bus"));
    rig.settle();
    CHECK(rig.keeper->files.contains(pathTo(rig.song("Bus"))));
}

TEST_CASE("a save that fails says why, and the song keeps its dot")
{
    DeskRig rig;
    rig.saveOpenSongAs("Bus");
    rig.edit(133);
    rig.keeper->nextTroubles = {SaveTrouble::other};
    rig.desk.save();
    rig.settle();
    CHECK(rig.asked().contains("was not saved"));
    CHECK(rig.askedText() == "Because.");
    CHECK(rig.desk.hasUnsavedChanges());
    SUBCASE("Try again")
    {
        rig.answer("Try again");
        CHECK_FALSE(rig.desk.hasUnsavedChanges());
        CHECK_FALSE(rig.keeper->allSaves.back().agreed); // Trying again agrees to nothing.
    }
    SUBCASE("Other place")
    {
        rig.answer("Other place");
        CHECK(rig.windows->isOpen());
    }
    SUBCASE("Cancel")
    {
        rig.answer("Cancel");
        CHECK(rig.desk.hasUnsavedChanges());
        CHECK(rig.desk.question() == nullptr);
    }
}

TEST_CASE("an export that fails says why and leaves the dot alone")
{
    DeskRig rig;
    rig.desk.exportProjectFile();
    rig.settle();
    rig.keeper->nextTroubles = {SaveTrouble::other};
    rig.windows->choose(rig.folders.exports.getChildFile("A.iconseq"));
    rig.settle();
    CHECK(rig.asked().contains("was not saved"));
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    rig.answer("Try again");
    CHECK(rig.keeper->files.contains(pathTo(rig.folders.exports.getChildFile("A.iconseq"))));
}

TEST_CASE("an export stays with the song it began with, also when another one is open by the time it is tried again")
{
    DeskRig rig;
    REQUIRE(rig.app.workspace.change(renameSong("Bus")));
    rig.edit(133);
    const auto wanted = rig.folders.exports.getChildFile("For the band.iconseq");
    const auto old = DeskRig::putOnDisk(wanted, "An older export");
    rig.desk.exportProjectFile();
    rig.settle();
    rig.keeper->holdsSavesBack = true;
    rig.windows->choose(wanted, false);
    rig.settle();
    rig.desk.newSong();
    rig.settle();
    rig.answer("Don't save");
    REQUIRE(rig.app.editor.song() == makeNewSong());
    rig.keeper->holdsSavesBack = false;

    SUBCASE("Try again")
    {
        rig.keeper->endSaveBadly(SaveTrouble::other);
        rig.settle();
        rig.answer("Try again");
        CHECK(savedSong(rig, wanted).tempo == Tempo{133});
    }
    SUBCASE("Replace")
    {
        rig.keeper->endSaveBadly(SaveTrouble::nameIsTaken);
        rig.settle();
        rig.answer("Replace");
        CHECK(rig.keeper->allSaves.back().agreed == old);
        CHECK(savedSong(rig, wanted).tempo == Tempo{133});
    }
    SUBCASE("Other place")
    {
        rig.keeper->endSaveBadly(SaveTrouble::other);
        rig.settle();
        rig.answer("Other place");
        REQUIRE(rig.windows->isOpen());
        CHECK(rig.windows->heading.contains("Export"));
        CHECK(rig.windows->startedAt.getFileName() == "Bus.iconseq"); // Its own title, not that of the open song.
        const auto other = rig.folders.exports.getChildFile("Other.iconseq");
        rig.windows->choose(other);
        rig.settle();
        CHECK(savedSong(rig, other).tempo == Tempo{133});
    }
    CHECK(rig.app.editor.song() == makeNewSong());
}

TEST_CASE("an export has the song as it was when the person asked for it")
{
    DeskRig rig;
    rig.edit(133);
    rig.desk.exportProjectFile();
    rig.settle();
    rig.edit(150); // While the system's window is open.
    const auto copy = rig.folders.exports.getChildFile("For the band.iconseq");
    rig.windows->choose(copy);
    rig.settle();
    CHECK(savedSong(rig, copy).tempo == Tempo{133});
}

TEST_CASE("the song's own file cannot be chosen for an export")
{
    DeskRig rig;
    rig.saveOpenSongAs("Bus");
    rig.edit(133);
    rig.desk.exportProjectFile();
    rig.settle();
    rig.windows->choose(rig.song("Bus"));
    rig.settle();
    CHECK(rig.asked() == "Nothing was saved.");
    CHECK(rig.askedText() == "This is the song's own file.");
    CHECK(savedSong(rig, rig.song("Bus")).tempo == Tempo{120});
    CHECK(rig.desk.hasUnsavedChanges());
    rig.answer("Other place");
    CHECK(rig.windows->isOpen());
    CHECK(rig.windows->heading.contains("Export"));
}

TEST_CASE("trouble that the keeper has is told, and the person can give up on "
          "a save")
{
    DeskRig rig;
    KeeperTrouble trouble{.kind = KeeperTrouble::Kind::noCopies,
                          .error = {ErrorKind::cannotWrite, "The disk is full."},
                          .save = {},
                          .number = 0};
    SUBCASE("no recovery copies")
    {
        rig.keeper->onTrouble(trouble);
        CHECK(rig.askedText().contains("The disk is full."));
        CHECK(rig.askedText().contains("unsaved work is lost"));
        rig.answer("OK");
    }
    SUBCASE("a save that is not finished")
    {
        trouble.kind = KeeperTrouble::Kind::saveNotFinished;
        trouble.save.file = pathTo(rig.song("Bus"));
        trouble.save.leftThere = {pathTo(rig.song("Bus backup"))};
        trouble.number = 7;
        rig.keeper->onTrouble(trouble);
        CHECK(rig.desk.question()->lines[0] == rig.song("Bus backup").getFullPathName());
        SUBCASE("Keep trying")
        {
            rig.answer("Keep trying");
            CHECK(rig.keeper->givenUp.empty());
        }
        SUBCASE("Give up")
        {
            rig.answer("Give up");
            CHECK(rig.keeper->givenUp == std::vector<std::uint64_t>{7});
        }
    }
    SUBCASE("files that stay behind")
    {
        trouble.kind = KeeperTrouble::Kind::filesLeft;
        trouble.save.leftThere = {pathTo(rig.song("Bus backup"))};
        rig.keeper->onTrouble(trouble);
        CHECK(rig.desk.question()->lines.size() == 1);
        rig.answer("OK");
    }
    SUBCASE("unsaved work that cannot be read")
    {
        trouble.kind = KeeperTrouble::Kind::workNotReadable;
        trouble.error = {ErrorKind::cannotRead, "There may be unsaved work."};
        trouble.save.leftThere = {pathTo(rig.song("Copy 3")), pathTo(rig.song("Copy 4"))};
        rig.keeper->onTrouble(trouble);
        CHECK(rig.askedText() == "There may be unsaved work.");
        CHECK(rig.desk.question()->lines ==
              juce::StringArray{rig.song("Copy 3").getFullPathName(), rig.song("Copy 4").getFullPathName()});
        CHECK(rig.desk.question()->answers.size() == 1);
        rig.answer("OK");
        CHECK(rig.keeper->givenUp.empty());
    }
    CHECK(rig.desk.question() == nullptr);
}

TEST_CASE("nothing else begins while a question or a file window is open")
{
    DeskRig rig;
    rig.edit();
    rig.desk.save();
    rig.settle();
    REQUIRE(rig.windows->isOpen());
    const auto heading = rig.windows->heading;
    rig.desk.newSong();
    rig.desk.chooseAndOpen();
    rig.desk.save();
    rig.desk.exportProjectFile();
    rig.desk.deleteSong(rig.song("Bus"));
    rig.desk.close([] { FAIL("The app must not close now."); });
    rig.settle();
    CHECK(rig.windows->heading == heading);
    CHECK(rig.desk.question() == nullptr);
    rig.windows->cancel();
    rig.settle();
    CHECK(rig.keeper->allSaves.empty());
}
