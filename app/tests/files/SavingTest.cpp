#include "DeskRig.h"
#include "core/edit/AutomationCommands.h"
#include "files/Paths.h"
#include "files/NewProject.h"

#include <filesystem>

using namespace iconsequence;
using test::DeskRig;

namespace {
const Song& savedSong(const DeskRig& rig, const juce::File& file)
{
    const auto found = rig.keeper->files.find(pathTo(file));
    REQUIRE(found != rig.keeper->files.end());
    return found->second.song;
}

#if !JUCE_WINDOWS
struct CannotBeRead {
    explicit CannotBeRead(const juce::File& file) : file(file)
    {
        std::error_code error;
        std::filesystem::permissions(pathTo(file), std::filesystem::perms::owner_write,
                                     std::filesystem::perm_options::replace, error);
        REQUIRE_FALSE(error);
    }
    ~CannotBeRead()
    {
        std::error_code error;
        std::filesystem::permissions(pathTo(file), std::filesystem::perms::owner_all,
                                     std::filesystem::perm_options::replace, error);
    }
    void canBeReadNow()
    {
        std::error_code error;
        std::filesystem::permissions(pathTo(file), std::filesystem::perms::owner_all,
                                     std::filesystem::perm_options::replace, error);
        REQUIRE_FALSE(error);
    }

    juce::File file;
};

struct RecoveredBus : DeskRig {
    RecoveredBus()
    {
        LeftCopy copy;
        copy.title = "Bus";
        copy.secondsSince1970 = 1'782'000'000;
        copy.original = pathTo(song("Bus"));
        keeper->leftCopies.push_back(copy);
        ReadSong read{test::songCalled("Bus"), {}, {}};
        read.origin.file = copy.original;
        read.origin.recoveredIn = std::shared_ptr<SongFolder>{std::shared_ptr<void>{}, somewhere()};
        keeper->recoverable.insert_or_assign("Bus", read);
        desk.start();
        settle();
    }

    static SongFolder* somewhere()
    {
        static int place = 0;
        return reinterpret_cast<SongFolder*>(&place);
    }
};
#endif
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
        CHECK(rig.desk.title() == "Other name"); // The title is the name of the file.
        CHECK(savedSong(rig, rig.song("Other name")).name == "Other name");
        CHECK(rig.ear.message == "Saved Other name.rib.");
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
    CHECK(rig.windows->startedAt.getFileName() == "Bus 2.rib");
    rig.windows->cancel();

    REQUIRE(rig.song("Bus 2").create().wasOk());
    REQUIRE(rig.app.workspace.change(renameSong("Bus 2")));
    rig.desk.save();
    rig.settle();
    CHECK(rig.windows->startedAt.getFileName() == "Bus 3.rib");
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
    CHECK(rig.windows->startedAt.getFileName() == "Untitled song.rib");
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

TEST_CASE("Save, Save as and the recovery copy get the song, and nothing that a selected automation note only shows")
{
    DeskRig rig;
    rig.saveOpenSongAs("Bus");
    auto& workspace = rig.app.workspace;
    workspace.showSide(PatternSide::automation);
    REQUIRE(workspace.change(setAutomationNote(0, {0, 4}, {.changes = {{"track.1.volume", 5.0}}})));
    workspace.tapSlot({0, 4});
    REQUIRE(workspace.songOnControls().tracks[0].volume == Volume{5});
    const Song song = rig.app.editor.song();
    REQUIRE(song.tracks[0].volume != Volume{5});
    rig.settle();
    REQUIRE(rig.keeper->current != nullptr);
    CHECK(rig.keeper->current->tracks == song.tracks); // The recovery copy is made of this one.
    rig.desk.save();
    rig.settle();
    CHECK(savedSong(rig, rig.song("Bus")).tracks == song.tracks);
    rig.desk.saveAs();
    rig.settle();
    rig.windows->choose(rig.song("Tram"));
    rig.settle();
    CHECK(savedSong(rig, rig.song("Tram")).tracks == song.tracks);
}

TEST_CASE("Save, Save as and the recovery copy get the song, and nothing that the controls only show while it plays")
{
    DeskRig rig;
    rig.saveOpenSongAs("Bus");
    auto& workspace = rig.app.workspace;
    REQUIRE(workspace.change(setSlot(0, {0, 0}, test::noteWith(60))));
    REQUIRE(workspace.change(setAutomationNote(
        0, {0, 0}, {.changes = {{"track.1.volume", 5.0}, {"master.volume", 7.0}, {"instrument.1.cutoff", 900.0}}})));
    const Song song = rig.app.editor.song();
    const auto mixer = workspace.showInPlay(HeardControls::Part::mixer);
    const auto controls = workspace.showInPlay(HeardControls::Part::instrument);
    workspace.togglePlay();
    rig.hear(0.1);
    rig.model.refreshHeardPlayhead();
    REQUIRE(workspace.songOnControls().tracks[0].volume == Volume{5});
    REQUIRE(workspace.songOnControls().masterVolume == Volume{7});
    REQUIRE(workspace.songOnControls().instruments != song.instruments);
    rig.settle();
    REQUIRE(rig.keeper->current != nullptr);
    // The recovery copy is made of this one. It has the title of the file.
    CHECK(rig.keeper->current->instruments == song.instruments);
    CHECK(rig.keeper->current->tracks == song.tracks);
    CHECK(rig.keeper->current->masterVolume == song.masterVolume);
    rig.desk.save();
    rig.settle();
    const auto checkFile = [&](const char* name) {
        const Song& saved = savedSong(rig, rig.song(name));
        CHECK(saved.instruments == song.instruments);
        CHECK(saved.tracks == song.tracks);
        CHECK(saved.masterVolume == song.masterVolume);
    };
    checkFile("Bus");
    rig.desk.saveAs();
    rig.settle();
    rig.windows->choose(rig.song("Tram"));
    rig.settle();
    checkFile("Tram");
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
    CHECK(rig.windows->startedAt.getFileName() == "Bus 2.rib");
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
    const auto copy = rig.folders.exports.getChildFile("For the band.rib");
    rig.windows->choose(copy);
    rig.settle();
    CHECK(savedSong(rig, copy).tempo == Tempo{133});
    CHECK(rig.desk.file() == rig.song("Bus"));
    CHECK(rig.desk.hasUnsavedChanges());
    CHECK(rig.ear.message == "Exported For the band.rib.");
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
    rig.windows->choose(stick.getChildFile("A.rib"));
    rig.settle();
    rig.desk.exportProjectFile();
    rig.settle();
    CHECK(rig.windows->startedAt.getParentDirectory() == rig.folders.exports);
    rig.windows->choose(mail.getChildFile("B.rib"));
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

#if !JUCE_WINDOWS
TEST_CASE("Save as over a file that cannot be read says why instead of asking to replace")
{
    DeskRig rig;
    rig.edit();
    const auto wanted = rig.song("Bus");
    const auto older = DeskRig::putOnDisk(wanted, "An older song");
    CannotBeRead unreadable{wanted};
    rig.desk.saveAs();
    rig.settle();
    rig.keeper->nextTroubles = {SaveTrouble::nameIsTaken};
    rig.windows->choose(wanted, false);
    rig.settle();

    REQUIRE(rig.desk.question() != nullptr);
    CHECK(rig.asked() == "Nothing was saved.");
    CHECK(rig.askedText() == questions::quoted("Bus.rib") +
                                  " cannot be replaced, because the app cannot read it. Another program may be using it. "
                                  "Close it there and try again, or choose another name.");
    CHECK_FALSE(rig.asked().contains("There already is a file"));

    SUBCASE("Try again after it can be read brings Replace, and Replace works")
    {
        unreadable.canBeReadNow();
        rig.answer("Try again");
        REQUIRE(rig.asked().contains("There already is a file called"));
        rig.answer("Replace");
        CHECK(rig.desk.file() == wanted);
        REQUIRE_FALSE(rig.keeper->allSaves.empty());
        CHECK(rig.keeper->allSaves.back().agreed == older);
        CHECK(wanted.loadFileAsString() == "An older song");
    }
    SUBCASE("Try again after the file is gone goes on")
    {
        REQUIRE(wanted.deleteFile());
        rig.answer("Try again");
        CHECK(rig.desk.question() == nullptr);
        CHECK(rig.desk.file() == wanted);
        REQUIRE_FALSE(rig.keeper->allSaves.empty());
        CHECK_FALSE(rig.keeper->allSaves.back().agreed);
    }
    SUBCASE("Other name")
    {
        rig.answer("Other name");
        REQUIRE(rig.windows->isOpen());
        const auto other = rig.song("Other");
        rig.windows->choose(other, false);
        rig.settle();
        CHECK(rig.desk.file() == other);
        unreadable.canBeReadNow();
        CHECK(wanted.loadFileAsString() == "An older song");
    }
    SUBCASE("Cancel")
    {
        rig.answer("Cancel");
        CHECK(rig.desk.question() == nullptr);
        CHECK(rig.desk.file() == juce::File{});
        unreadable.canBeReadNow();
        CHECK(wanted.loadFileAsString() == "An older song");
    }
}

TEST_CASE("Save during the look at a file that cannot be read leaves the old file as it is after Cancel")
{
    DeskRig rig;
    rig.saveOpenSongAs("Tram");
    rig.edit();
    const auto wanted = rig.song("Bus");
    DeskRig::putOnDisk(wanted, "An older song");
    const CannotBeRead unreadable{wanted};
    rig.desk.saveAs();
    rig.settle();
    rig.windows->choose(wanted, true);
    rig.desk.save();
    rig.settle();
    REQUIRE(rig.asked() == "Nothing was saved.");
    rig.answer("Cancel");
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.keeper->allSaves.empty());
    CHECK(rig.desk.file() == rig.song("Tram"));
    CHECK(rig.desk.hasUnsavedChanges());
}

TEST_CASE("Save as after the system window asked also says why a file cannot be read")
{
    DeskRig rig;
    rig.edit();
    const auto wanted = rig.song("Bus");
    const auto older = DeskRig::putOnDisk(wanted, "An older song");
    CannotBeRead unreadable{wanted};
    rig.desk.saveAs();
    rig.settle();
    rig.windows->choose(wanted, true);
    rig.settle();

    REQUIRE(rig.desk.question() != nullptr);
    CHECK(rig.asked() == "Nothing was saved.");
    CHECK(rig.askedText() == questions::quoted("Bus.rib") +
                                  " cannot be replaced, because the app cannot read it. Another program may be using it. "
                                  "Close it there and try again, or choose another name.");
    CHECK_FALSE(rig.asked().contains("There already is a file"));
    CHECK(rig.keeper->allSaves.empty());

    SUBCASE("Try again after it can be read")
    {
        unreadable.canBeReadNow();
        rig.answer("Try again");
        REQUIRE(rig.asked().contains("There already is a file called"));
        CHECK(rig.keeper->allSaves.empty());
        CHECK(wanted.loadFileAsString() == "An older song");
        rig.answer("Replace");
        CHECK(rig.desk.question() == nullptr);
        CHECK(rig.desk.file() == wanted);
        REQUIRE_FALSE(rig.keeper->allSaves.empty());
        CHECK(rig.keeper->allSaves.back().agreed == older);
        CHECK(wanted.loadFileAsString() == "An older song");
    }
    SUBCASE("Other name")
    {
        rig.answer("Other name");
        REQUIRE(rig.windows->isOpen());
        const auto other = rig.song("Other");
        rig.windows->choose(other, false);
        rig.settle();
        CHECK(rig.desk.file() == other);
        unreadable.canBeReadNow();
        CHECK(wanted.loadFileAsString() == "An older song");
    }
    SUBCASE("Cancel")
    {
        rig.answer("Cancel");
        CHECK(rig.desk.question() == nullptr);
        CHECK(rig.desk.file() == juce::File{});
        CHECK(rig.keeper->allSaves.empty());
        unreadable.canBeReadNow();
        CHECK(wanted.loadFileAsString() == "An older song");
    }
}

TEST_CASE("Export project file over a file that cannot be read says why instead of asking to replace")
{
    DeskRig rig;
    rig.edit();
    const auto wanted = rig.folders.exports.getChildFile("Night bus.rib");
    const auto older = DeskRig::putOnDisk(wanted, "An older export");
    CannotBeRead unreadable{wanted};
    rig.desk.exportProjectFile();
    rig.settle();
    rig.keeper->nextTroubles = {SaveTrouble::nameIsTaken};
    rig.windows->choose(wanted, false);
    rig.settle();

    REQUIRE(rig.desk.question() != nullptr);
    CHECK(rig.asked() == "Nothing was saved.");
    CHECK(rig.askedText() == questions::quoted("Night bus.rib") +
                                  " cannot be replaced, because the app cannot read it. Another program may be using it. "
                                  "Close it there and try again, or choose another name.");
    CHECK_FALSE(rig.asked().contains("There already is a file"));

    SUBCASE("Try again after it can be read brings Replace, and Replace works")
    {
        unreadable.canBeReadNow();
        rig.answer("Try again");
        REQUIRE(rig.asked().contains("There already is a file called"));
        rig.answer("Replace");
        REQUIRE_FALSE(rig.keeper->allSaves.empty());
        CHECK(rig.keeper->allSaves.back().agreed == older);
        CHECK(rig.keeper->files.contains(pathTo(wanted)));
        CHECK(wanted.loadFileAsString() == "An older export");
    }
    SUBCASE("Try again after the file is gone goes on")
    {
        REQUIRE(wanted.deleteFile());
        rig.answer("Try again");
        CHECK(rig.desk.question() == nullptr);
        REQUIRE_FALSE(rig.keeper->allSaves.empty());
        CHECK_FALSE(rig.keeper->allSaves.back().agreed);
        CHECK(rig.keeper->files.contains(pathTo(wanted)));
    }
    SUBCASE("Other name")
    {
        rig.answer("Other name");
        REQUIRE(rig.windows->isOpen());
        const auto other = rig.folders.exports.getChildFile("Other.rib");
        rig.windows->choose(other, false);
        rig.settle();
        CHECK(rig.keeper->files.contains(pathTo(other)));
        unreadable.canBeReadNow();
        CHECK(wanted.loadFileAsString() == "An older export");
    }
    SUBCASE("Cancel")
    {
        rig.answer("Cancel");
        CHECK(rig.desk.question() == nullptr);
        CHECK_FALSE(rig.keeper->files.contains(pathTo(wanted)));
        unreadable.canBeReadNow();
        CHECK(wanted.loadFileAsString() == "An older export");
    }
}

TEST_CASE("Export project file after the system window asked also says why a file cannot be read")
{
    DeskRig rig;
    rig.edit();
    const auto wanted = rig.folders.exports.getChildFile("Night bus.rib");
    const auto older = DeskRig::putOnDisk(wanted, "An older export");
    CannotBeRead unreadable{wanted};
    rig.desk.exportProjectFile();
    rig.settle();
    rig.windows->choose(wanted, true);
    rig.settle();

    REQUIRE(rig.desk.question() != nullptr);
    CHECK(rig.asked() == "Nothing was saved.");
    CHECK(rig.askedText() == questions::quoted("Night bus.rib") +
                                  " cannot be replaced, because the app cannot read it. Another program may be using it. "
                                  "Close it there and try again, or choose another name.");
    CHECK_FALSE(rig.asked().contains("There already is a file"));
    CHECK(rig.keeper->allSaves.empty());

    unreadable.canBeReadNow();
    rig.answer("Try again");
    REQUIRE(rig.asked().contains("There already is a file called"));
    CHECK(rig.keeper->allSaves.empty());
    CHECK(wanted.loadFileAsString() == "An older export");
    rig.answer("Replace");
    CHECK(rig.desk.question() == nullptr);
    REQUIRE_FALSE(rig.keeper->allSaves.empty());
    CHECK(rig.keeper->allSaves.back().agreed == older);
    CHECK(rig.keeper->files.contains(pathTo(wanted)));
    CHECK(wanted.loadFileAsString() == "An older export");
}

TEST_CASE("Save as over a file that gets new contents before Try again asks before replacing")
{
    DeskRig rig;
    rig.edit();
    const auto wanted = rig.song("Bus");
    DeskRig::putOnDisk(wanted, "An older song");
    CannotBeRead unreadable{wanted};
    rig.desk.saveAs();
    rig.settle();
    rig.windows->choose(wanted, true);
    rig.settle();
    REQUIRE(rig.asked() == "Nothing was saved.");

    unreadable.canBeReadNow();
    const auto newer = DeskRig::putOnDisk(wanted, "New song contents");
    rig.answer("Try again");
    REQUIRE(rig.asked().contains("There already is a file called"));
    CHECK(rig.keeper->allSaves.empty());
    CHECK(wanted.loadFileAsString() == "New song contents");

    SUBCASE("Cancel")
    {
        rig.answer("Cancel");
        CHECK(rig.desk.question() == nullptr);
        CHECK(rig.keeper->allSaves.empty());
        CHECK(wanted.loadFileAsString() == "New song contents");
    }
    SUBCASE("Replace")
    {
        rig.answer("Replace");
        CHECK(rig.desk.file() == wanted);
        REQUIRE_FALSE(rig.keeper->allSaves.empty());
        CHECK(rig.keeper->allSaves.back().agreed == newer);
        CHECK(wanted.loadFileAsString() == "New song contents");
    }
}

TEST_CASE("Export project file over a file that gets new contents before Try again asks before replacing")
{
    DeskRig rig;
    rig.edit();
    const auto wanted = rig.folders.exports.getChildFile("Night bus.rib");
    DeskRig::putOnDisk(wanted, "An older export");
    CannotBeRead unreadable{wanted};
    rig.desk.exportProjectFile();
    rig.settle();
    rig.windows->choose(wanted, true);
    rig.settle();
    REQUIRE(rig.asked() == "Nothing was saved.");

    unreadable.canBeReadNow();
    const auto newer = DeskRig::putOnDisk(wanted, "New export contents");
    rig.answer("Try again");
    REQUIRE(rig.asked().contains("There already is a file called"));
    CHECK(rig.keeper->allSaves.empty());
    CHECK(wanted.loadFileAsString() == "New export contents");

    SUBCASE("Cancel")
    {
        rig.answer("Cancel");
        CHECK(rig.desk.question() == nullptr);
        CHECK(rig.keeper->allSaves.empty());
        CHECK(wanted.loadFileAsString() == "New export contents");
    }
    SUBCASE("Replace")
    {
        rig.answer("Replace");
        CHECK(rig.desk.question() == nullptr);
        REQUIRE_FALSE(rig.keeper->allSaves.empty());
        CHECK(rig.keeper->allSaves.back().agreed == newer);
        CHECK(rig.keeper->files.contains(pathTo(wanted)));
        CHECK(wanted.loadFileAsString() == "New export contents");
    }
}

TEST_CASE("Save over a recovered song whose file cannot be read asks before replacing new contents")
{
    RecoveredBus rig;
    REQUIRE(rig.asked().startsWith("Recover"));
    const auto file = rig.song("Bus");
    DeskRig::putOnDisk(file, "An older song");
    CannotBeRead unreadable{file};
    rig.answer("Recover");
    REQUIRE(rig.desk.hasUnsavedChanges());

    rig.desk.save();
    rig.settle();
    REQUIRE(rig.desk.question() != nullptr);
    CHECK(rig.asked() == "Nothing was saved.");

    unreadable.canBeReadNow();
    const auto newer = DeskRig::putOnDisk(file, "Newer contents");
    rig.answer("Try again");
    REQUIRE(rig.asked().contains("Replace"));
    CHECK(rig.keeper->allSaves.empty());
    CHECK(file.loadFileAsString() == "Newer contents");
    rig.answer("Replace");
    CHECK(rig.desk.file() == file);
    REQUIRE_FALSE(rig.keeper->allSaves.empty());
    CHECK(rig.keeper->allSaves.back().agreed == newer);
    CHECK(file.loadFileAsString() == "Newer contents");
}

TEST_CASE("Save puts a recovered song where its file was, and asks nothing when no file is there any more")
{
    RecoveredBus rig;
    rig.answer("Recover");
    REQUIRE(rig.desk.hasUnsavedChanges());
    rig.desk.save();
    rig.settle();
    CHECK(rig.desk.question() == nullptr);
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    CHECK(rig.desk.file() == rig.song("Bus"));
    REQUIRE(rig.keeper->allSaves.size() == 1);
    CHECK_FALSE(rig.keeper->allSaves.back().agreed); // So a file that comes there meanwhile is not replaced.
}

TEST_CASE("Save as over the open song's changed file that cannot be read asks before replacing")
{
    DeskRig rig;
    rig.saveOpenSongAs("Bus");
    rig.edit(133);
    const auto wanted = rig.song("Bus");
    const auto changed = DeskRig::putOnDisk(wanted, "Changed on disk");
    CannotBeRead unreadable{wanted};
    rig.desk.saveAs();
    rig.settle();
    rig.windows->choose(wanted, true);
    rig.settle();
    REQUIRE(rig.asked() == "Nothing was saved.");

    unreadable.canBeReadNow();
    rig.answer("Try again");
    REQUIRE(rig.asked().contains("was changed somewhere else"));
    const auto& question = *rig.desk.question();
    REQUIRE(question.answers.size() == 3);
    CHECK(question.answers[0].label == "Save as");
    CHECK(question.answers[1].label == "Replace");
    CHECK(question.answers[2].label == "Cancel");
    CHECK(rig.keeper->allSaves.empty());
    CHECK(wanted.loadFileAsString() == "Changed on disk");
    rig.answer("Replace");
    CHECK(rig.desk.file() == wanted);
    REQUIRE_FALSE(rig.keeper->allSaves.empty());
    CHECK(rig.keeper->allSaves.back().agreed == changed);
    CHECK(wanted.loadFileAsString() == "Changed on disk");
}

TEST_CASE("a file that appears under a free name that cannot be read is asked about before replacing")
{
    DeskRig rig;
    rig.edit();
    SUBCASE("Save as")
    {
        const auto wanted = rig.song("Bus");
        rig.desk.saveAs();
        rig.settle();
        REQUIRE_FALSE(wanted.exists());
        DeskRig::putOnDisk(wanted, "New contents");
        CannotBeRead unreadable{wanted};
        rig.windows->choose(wanted, true);
        rig.settle();
        REQUIRE(rig.asked() == "Nothing was saved.");

        unreadable.canBeReadNow();
        rig.answer("Try again");
        REQUIRE(rig.asked().contains("There already is a file called"));
        CHECK(rig.keeper->allSaves.empty());
        CHECK(wanted.loadFileAsString() == "New contents");

        SUBCASE("Cancel")
        {
            rig.answer("Cancel");
            CHECK(rig.keeper->allSaves.empty());
            CHECK(wanted.loadFileAsString() == "New contents");
        }
        SUBCASE("Replace")
        {
            rig.answer("Replace");
            CHECK(rig.desk.file() == wanted);
            CHECK(wanted.loadFileAsString() == "New contents");
        }
    }
    SUBCASE("Export project file")
    {
        const auto wanted = rig.folders.exports.getChildFile("Night bus.rib");
        rig.desk.exportProjectFile();
        rig.settle();
        REQUIRE_FALSE(wanted.exists());
        DeskRig::putOnDisk(wanted, "New contents");
        CannotBeRead unreadable{wanted};
        rig.windows->choose(wanted, true);
        rig.settle();
        REQUIRE(rig.asked() == "Nothing was saved.");

        unreadable.canBeReadNow();
        rig.answer("Try again");
        REQUIRE(rig.asked().contains("There already is a file called"));
        CHECK(rig.keeper->allSaves.empty());
        CHECK(wanted.loadFileAsString() == "New contents");

        SUBCASE("Cancel")
        {
            rig.answer("Cancel");
            CHECK(rig.keeper->allSaves.empty());
            CHECK(wanted.loadFileAsString() == "New contents");
        }
        SUBCASE("Replace")
        {
            rig.answer("Replace");
            CHECK(rig.keeper->files.contains(pathTo(wanted)));
            CHECK(wanted.loadFileAsString() == "New contents");
        }
    }
}
#endif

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
    rig.windows->choose(rig.disk.folder.getChildFile("Stick/Bus.rib"));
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
    rig.windows->choose(rig.folders.exports.getChildFile("A.rib"));
    rig.settle();
    CHECK(rig.asked().contains("was not saved"));
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    rig.answer("Try again");
    CHECK(rig.keeper->files.contains(pathTo(rig.folders.exports.getChildFile("A.rib"))));
}

TEST_CASE("an export stays with the song it began with, also when another one is open by the time it is tried again")
{
    DeskRig rig;
    REQUIRE(rig.app.workspace.change(renameSong("Bus")));
    rig.edit(133);
    const auto wanted = rig.folders.exports.getChildFile("For the band.rib");
    const auto old = DeskRig::putOnDisk(wanted, "An older export");
    rig.desk.exportProjectFile();
    rig.settle();
    rig.keeper->holdsSavesBack = true;
    rig.windows->choose(wanted, false);
    rig.settle();
    rig.desk.newSong();
    rig.settle();
    rig.answer("Don't save");
    REQUIRE(rig.app.editor.song() == makeNewProject());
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
        CHECK(rig.windows->startedAt.getFileName() == "Bus.rib"); // Its own title, not that of the open song.
        const auto other = rig.folders.exports.getChildFile("Other.rib");
        rig.windows->choose(other);
        rig.settle();
        CHECK(savedSong(rig, other).tempo == Tempo{133});
    }
    CHECK(rig.app.editor.song() == makeNewProject());
}

TEST_CASE("an export has the song as it was when the person asked for it")
{
    DeskRig rig;
    rig.edit(133);
    rig.desk.exportProjectFile();
    rig.settle();
    rig.edit(150); // While the system's window is open.
    const auto copy = rig.folders.exports.getChildFile("For the band.rib");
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
