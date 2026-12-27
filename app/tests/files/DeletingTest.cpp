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
        desk.answer(0);
    }

    // Everything that would put another song in the place of the open one, or delete a second one.
    void tryAnotherSong()
    {
        desk.newSong();
        desk.deleteSong(song("Bus"));
        CHECK(desk.question() == nullptr);
        CHECK(app.editor.song().name == "Tram");
    }

    bool hasClosed = false;
};
} // namespace

TEST_CASE("between Delete and the moment when the app knows that the file is gone, no other song can be chosen")
{
    Deleting rig;
    rig.tryAnotherSong();
    rig.keeper->deliver(); // No save runs, so the file goes to the Recycle Bin now. The answer has not arrived yet.
    rig.tryAnotherSong();
    SUBCASE("and the open one stays as it is") {}
    SUBCASE("but the open one can be saved")
    {
        rig.desk.save();
        rig.settle();
        REQUIRE(rig.keeper->allSaves.size() == 1);
        CHECK(rig.keeper->allSaves.front().file == pathTo(rig.song("Tram")));
        CHECK_FALSE(rig.desk.hasUnsavedChanges());
        rig.edit(98);
    }
    rig.settle();
    CHECK(rig.recycled == std::vector{rig.song("Bus")});
    CHECK(rig.app.editor.song().name == "Tram");
    CHECK(rig.desk.question() == nullptr);

    CHECK(rig.desk.hasUnsavedChanges());
    rig.desk.close([&] { rig.hasClosed = true; });
    rig.settle();
    CHECK_FALSE(rig.hasClosed);
    CHECK(rig.asked().contains("Save changes"));
}

TEST_CASE("closing the app while a song is being deleted asks about the open one, and the other one goes all the same")
{
    Deleting rig;
    rig.desk.close([&] { rig.hasClosed = true; });
    rig.settle();
    CHECK(rig.asked().contains("Save changes"));
    CHECK_FALSE(rig.hasClosed);
    CHECK(rig.recycled == std::vector{rig.song("Bus")});
    rig.answer("Don't save");
    CHECK(rig.hasClosed);
}

TEST_CASE("a song that is dropped on the page while another one is being deleted opens afterwards")
{
    Deleting rig;
    rig.addSong("Ferry");
    rig.desk.open(rig.song("Ferry"));
    rig.keeper->deliver();
    CHECK(rig.app.editor.song().name == "Tram");
    rig.settle();
    CHECK(rig.asked().contains("Save changes"));
    rig.answer("Don't save");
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

TEST_CASE("a save or an export that is tried again does not go over a song that is just being deleted")
{
    DeskRig rig;
    const auto bus = rig.song("Bus");
    const auto bin = pathTo(rig.disk.folder.getChildFile("Bin"));
    rig.realRecycleBin = [&](const juce::File& file) {
        rig.drive.waitFor(bin);
        rig.recycled.push_back(file);
        return file.deleteFile();
    };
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
    rig.drive.stopAnswering(bin);
    rig.desk.answer(0);
    rig.keeper->endSaveBadly(SaveTrouble::other);
    rig.keeper->holdsSavesBack = false;
    REQUIRE(rig.waitUntil([&] { return rig.asked().contains("was not saved") && rig.drive.isAsked(); }));
    rig.desk.answer(0); // Try again.
    REQUIRE(rig.waitUntil([&] { return rig.desk.question() != nullptr; }));
    CHECK(rig.asked() == "Bus is being deleted.");
    CHECK(rig.keeper->allSaves.size() == 1);
    rig.drive.letAnswer();
    rig.settle();
    CHECK(rig.recycled == std::vector{bus});
    rig.answer("Other name"); // And now that name is free again.
    rig.windows->choose(bus);
    rig.settle();
    CHECK(rig.keeper->allSaves.size() == 2);
    CHECK(rig.keeper->files.contains(pathTo(bus)));
}
