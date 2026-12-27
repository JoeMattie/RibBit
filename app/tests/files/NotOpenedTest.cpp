#include "RealRig.h"
#include "songfile/format/SongText.h"

namespace iconsequence::test {

// Somebody has unsaved changes, agrees to let them go, and then the other song cannot be opened. These use the real
// keeper and real files.

namespace {
std::string songAt(const juce::String& title, int tempo)
{
    auto song = songCalled(title.toStdString());
    song.tempo = Tempo{tempo};
    return songToText(song, soundRulesOf(controlTable())).value();
}

int tempoIn(const juce::File& file)
{
    const auto read = songFromText(file.loadFileAsString().toStdString(), soundRulesOf(controlTable()));
    return read ? read.value().song.tempo.value() : 0;
}

// Whether a recovery copy holds the song at this tempo.
bool hasCopyAt(const juce::File& recovery, int tempo)
{
    const auto files = recovery.findChildFiles(juce::File::findFiles, true);
    return std::ranges::any_of(files, [tempo](const juce::File& file) { return tempoIn(file) == tempo; });
}

juce::String asked(const SongDesk& desk)
{
    return desk.question() != nullptr ? desk.question()->title : juce::String{};
}
} // namespace

TEST_CASE("a song that cannot be opened after Don't save costs nobody the open song, its changes or its recovery copy")
{
    TemporaryFolder place;
    const auto folders = place.appFolders();
    const auto own = folders.songs.getChildFile("Bus.rib");
    const auto other = folders.songs.getChildFile("Other.rib");
    DeskRig::putOnDisk(own, songAt("Bus", 100));

    juce::String why;
    std::function<void(DiskWithOthers&)> prepare;
    SUBCASE("a link whose song has gone")
    {
        why = "This song is not there any more.";
        const auto gone = place.folder.getChildFile("Elsewhere/Other.rib");
        DeskRig::putOnDisk(gone, songAt("Other", 60));
        if (!gone.createSymbolicLink(other, false)) {
            MESSAGE("Nothing was tested. Only an administrator can make a link on this computer.");
            return;
        }
        REQUIRE(gone.deleteFile());
    }
    SUBCASE("a file that is no song")
    {
        why = "This is not a RibBit song.";
        DeskRig::putOnDisk(other, "Milk, bread and strings");
    }
    SUBCASE("a file that cannot be read")
    {
        why = "This song may not be opened by you.";
        DeskRig::putOnDisk(other, songAt("Other", 60));
        prepare = [file = pathTo(other)](DiskWithOthers& disk) {
            disk.beforeRead = [file](const auto& path) {
                return path == file ? std::optional{DiskResult::notAllowed} : std::nullopt;
            };
        };
    }

    RealRig rig{folders, {}, prepare};
    rig.open(own);
    rig.edit(133);
    REQUIRE(rig.waitUntil([&] { return hasCopyAt(folders.recovery, 133); }, 20'000));

    rig.desk.open(other);
    rig.waitForQuestion();
    REQUIRE(asked(rig.desk) == "Save changes to " + questions::quoted("Bus") + "?");
    rig.answer("Don't save");
    rig.waitForQuestion();
    CHECK(asked(rig.desk) == questions::quoted("Other.rib") + " was not opened.");
    CHECK(rig.desk.question()->text.startsWith(why));
    CHECK(hasCopyAt(folders.recovery, 133)); // Also while they read this.
    rig.answer("OK");
    REQUIRE(rig.waitUntil([&] { return !rig.desk.isLookingAtDisk() && rig.desk.question() == nullptr; }));

    CHECK(rig.app.editor.song().name == "Bus");
    CHECK(rig.tempo() == Tempo{133});
    CHECK(rig.desk.hasUnsavedChanges());
    CHECK(rig.desk.file() == own);
    CHECK(tempoIn(own) == 100);
    CHECK(hasCopyAt(folders.recovery, 133));

    { // A crash now loses nothing. The first app still runs and holds its own folder.
        auto afterCrash = folders;
        afterCrash.recovery = place.folder.getChildFile("Recovery after the crash");
        REQUIRE(folders.recovery.copyDirectoryTo(afterCrash.recovery));
        RealRig next{afterCrash};
        next.waitForQuestion();
        CHECK(asked(next.desk).startsWith("Recover "));
        next.answer("Recover");
        REQUIRE(next.waitUntil([&] { return next.desk.hasUnsavedChanges(); }));
        CHECK(next.tempo() == Tempo{133});
        CHECK(next.desk.file() == own);
    }

    // The next change gets a copy as well.
    rig.edit(144);
    CHECK(rig.waitUntil([&] { return hasCopyAt(folders.recovery, 144); }, 20'000));

    // Undo and Redo go on where they were.
    rig.app.workspace.undo();
    CHECK(rig.tempo() == Tempo{133});
    CHECK(rig.desk.hasUnsavedChanges());
    rig.app.workspace.undo();
    CHECK(rig.tempo() == Tempo{100});
    CHECK(rig.waitUntil([&] { return !rig.desk.hasUnsavedChanges(); }));
    CHECK_FALSE(rig.app.editor.canUndo());
    rig.app.workspace.redo();
    CHECK(rig.tempo() == Tempo{133});
    CHECK(rig.desk.hasUnsavedChanges());

    rig.desk.save();
    CHECK(rig.waitUntil([&] { return !rig.desk.hasUnsavedChanges(); }));
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.desk.file() == own);
    CHECK(tempoIn(own) == 133);
}

} // namespace iconsequence::test
