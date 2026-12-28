#include "DeskRig.h"
#include "files/Paths.h"

using namespace iconsequence;
using test::DeskRig;

namespace {
// Another song is open with unsaved changes, and the person has just said yes to deleting Bus.
struct Deleting : DeskRig {
    Deleting()
    {
        addSong("Tram");
        saveOpenSongAs("Bus");
        putOnDisk(song("Bus"), "bus"); // The desk looks at the real file.
        desk.open(song("Tram"));
        settle();
        REQUIRE(desk.file() == song("Tram"));
        edit(97);
        askToDelete(song("Bus"));
        REQUIRE(asked().contains("Move"));
        desk.answer(0, desk.questionNumber());
    }

    // Everything that could save into the file that goes, or leave the song without a question.
    void tryEverything()
    {
        desk.save();
        desk.saveAs();
        desk.newSong();
        desk.exportProjectFile();
        desk.deleteSong(song("Bus"));
        desk.close([this] { hasClosed = true; });
        CHECK(keeper->allSaves.empty());
        CHECK_FALSE(windows->isOpen());
        CHECK_FALSE(hasClosed);
        CHECK(desk.question() == nullptr);
    }

    bool hasClosed = false;
};
} // namespace

TEST_CASE("nothing else begins between Delete and the moment when the app knows that the file is gone")
{
    Deleting rig;
    rig.tryEverything();
    rig.keeper->deliver(); // No save runs, so the file goes to the Recycle Bin now. The answer has not arrived yet.
    rig.tryEverything();
    rig.settle();
    CHECK(rig.recycled == std::vector{rig.song("Bus")});
    CHECK(rig.app.editor.song().name == "Tram");
    REQUIRE(rig.keeper->allSaves.size() == 1); // The Save has waited until Bus was gone.
    CHECK(rig.keeper->allSaves.front().file == pathTo(rig.song("Tram")));
    CHECK_FALSE(rig.desk.hasUnsavedChanges());

    rig.edit(144);
    rig.desk.close([&] { rig.hasClosed = true; });
    rig.settle();
    CHECK_FALSE(rig.hasClosed);
    CHECK(rig.asked().contains("Save changes"));
}

TEST_CASE("a song that is dropped on the page while another one is being deleted opens afterwards")
{
    Deleting rig;
    rig.addSong("Ferry");
    rig.desk.open(rig.song("Ferry"));
    rig.keeper->deliver();
    CHECK(rig.app.editor.song().name == "Tram");
    rig.settle();
    CHECK(rig.asked().startsWith("You are about to lose changes"));
    rig.answer("Lose changes");
    CHECK(rig.app.editor.song().name == "Ferry");
}

TEST_CASE("after a file could not be deleted, everything can be done again")
{
    Deleting rig;
    rig.recycleBinWorks = false;
    rig.settle();
    CHECK(rig.asked().contains("was not deleted"));
    rig.answer("OK");
    rig.edit(133);
    rig.desk.save();
    rig.settle();
    CHECK(rig.keeper->allSaves.size() == 1);
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
}

TEST_CASE("a save or an export that is tried again waits until the file of the deleted song is gone")
{
    DeskRig rig;
    const auto bus = rig.song("Bus");
    rig.addSong("Bus");
    REQUIRE(rig.app.workspace.change(renameSong("Tram")));
    rig.keeper->holdsSavesBack = true;
    SUBCASE("a save")
    {
        rig.desk.saveAs();
    }
    SUBCASE("an export")
    {
        rig.desk.exportProjectFile();
    }
    rig.settle();
    rig.windows->choose(bus);
    rig.settle();
    DeskRig::putOnDisk(bus, "bus");
    rig.askToDelete(bus);
    REQUIRE(rig.asked().contains("Move"));
    rig.desk.answer(0, rig.desk.questionNumber());
    rig.keeper->endSaveBadly(SaveTrouble::other);
    rig.keeper->holdsSavesBack = false;
    rig.keeper->deliver();
    REQUIRE(rig.asked().contains("was not saved"));
    rig.desk.answer(0, rig.desk.questionNumber()); // Try again.
    rig.keeper->deliver();
    CHECK(rig.keeper->allSaves.size() == 1);
    rig.settle();
    CHECK(rig.recycled == std::vector{bus});
    CHECK(rig.keeper->allSaves.size() == 2);
    CHECK(rig.keeper->files.contains(pathTo(bus)));
}
